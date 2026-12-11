// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_loader.hpp"

#include <array>
#include <cerrno>
#include <map>
#include <string>
#include <system_error>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "fs/root_directory.hpp"
#include "hooks/hook_parser.hpp"

namespace kpb::hooks {

namespace {

constexpr std::string_view hook_extension = ".hook";
constexpr std::string_view disabled_target = "/dev/null";
constexpr std::array<std::string_view, 2> hook_directories = {"usr/share/kpb/hooks",
                                                              "etc/kpb/hooks"};

/// Write permission for anyone but the owner.
constexpr mode_t written_by_others = static_cast<mode_t>(S_IWGRP) | static_cast<mode_t>(S_IWOTH);

core::Warning untrusted(const std::filesystem::path& path) {
    return core::Warning(core::WarningCode::HookUntrusted, {path.string()});
}

/// Owned by the trusted owner and not writable by group or others (D56).
bool is_trusted(const struct stat& status, uid_t owner) {
    return status.st_uid == owner && (status.st_mode & written_by_others) == 0;
}

bool is_trusted(const fs::FileDescriptor& descriptor, uid_t owner) {
    struct stat status{};
    return ::fstat(descriptor.get(), &status) == 0 && is_trusted(status, owner);
}

/// One of the two hook directories, held open.
struct HookDirectory {
    fs::FileDescriptor descriptor;
    std::string relative;
};

/// Where a hook file is: the directory that has it, and its name there.
struct HookFile {
    const HookDirectory* directory;
    std::string name;
};

/// Opens a hook directory if it exists and is trusted, with a warning if not.
///
/// The walk starts at the root and opens each level from the descriptor of the
/// one above, without following symlinks; every level is checked on the
/// descriptor that leads to the next. So the directory read is exactly the
/// one whose chain was checked (D183, D203).
std::optional<HookDirectory> open_hook_directory(const fs::RootDirectory& root,
                                                 std::string_view relative, uid_t owner,
                                                 std::vector<core::Warning>& warnings) {
    auto opened = root.open_below("", O_RDONLY | O_DIRECTORY, fs::Resolution::InRoot);
    if (!opened) {
        return std::nullopt;
    }
    fs::FileDescriptor current = std::move(*opened);
    std::string_view rest = relative;
    while (true) {
        if (!is_trusted(current, owner)) {
            warnings.push_back(untrusted(root.shown(relative)));
            return std::nullopt;
        }
        if (rest.empty()) {
            return HookDirectory{.descriptor = std::move(current),
                                 .relative = std::string(relative)};
        }
        const std::size_t slash = rest.find('/');
        const std::string level(rest.substr(0, slash));
        rest = slash == std::string_view::npos ? std::string_view{} : rest.substr(slash + 1);
        fs::FileDescriptor next(::openat(current.get(), level.c_str(),
                                         O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
        if (!next.is_open()) {
            if (errno == ENOENT) {
                return std::nullopt; // no hooks there
            }
            // A symlink (ELOOP), or something that is not a directory.
            warnings.push_back(untrusted(root.shown(relative)));
            return std::nullopt;
        }
        current = std::move(next);
    }
}

/// The *.hook entries of a directory, by file name.
std::map<std::string, HookFile> list_hook_files(const HookDirectory& directory) {
    std::map<std::string, HookFile> files;
    std::error_code error;
    const std::filesystem::path listed = fs::path_through(directory.descriptor, "");
    for (const auto& entry : std::filesystem::directory_iterator(listed, error)) {
        const std::filesystem::path name = entry.path().filename();
        if (name.extension() == hook_extension) {
            files.emplace(name.string(), HookFile{.directory = &directory, .name = name.string()});
        }
    }
    return files;
}

bool is_disabling_link(const HookFile& file) {
    std::array<char, 16> target{};
    const ssize_t length = ::readlinkat(file.directory->descriptor.get(), file.name.c_str(),
                                        target.data(), target.size());
    return length >= 0 &&
           std::string_view(target.data(), static_cast<std::size_t>(length)) == disabled_target;
}

core::Expected<std::string> read_text(const fs::FileDescriptor& descriptor,
                                      const std::filesystem::path& shown) {
    std::string text;
    std::array<char, 4096> buffer{};
    while (true) {
        const ssize_t count = ::read(descriptor.get(), buffer.data(), buffer.size());
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                               {shown.string(), std::to_string(errno)}));
        }
        if (count == 0) {
            return text;
        }
        text.append(buffer.data(), static_cast<std::size_t>(count));
    }
}

/// What reading one hook file gave.
enum class FileState : std::uint8_t { Read, Skipped, Untrusted };

/// Opens a hook without following a symlink, and decides on that descriptor
/// alone, so the file cannot be swapped between the check and the read (D183).
core::Expected<FileState> read_hook_file(const HookFile& file, uid_t owner, std::string& text) {
    const fs::FileDescriptor descriptor(::openat(file.directory->descriptor.get(),
                                                 file.name.c_str(),
                                                 O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    if (!descriptor.is_open()) {
        // A symlink is no longer accepted, other than the /dev/null one (D183).
        return errno == ELOOP ? FileState::Untrusted : FileState::Skipped;
    }
    struct stat status{};
    if (::fstat(descriptor.get(), &status) != 0 || !S_ISREG(status.st_mode)) {
        return FileState::Skipped;
    }
    if (!is_trusted(status, owner)) {
        return FileState::Untrusted;
    }
    const std::filesystem::path shown = std::filesystem::path(file.directory->relative) / file.name;
    auto read = read_text(descriptor, shown);
    if (!read) {
        return std::unexpected(read.error());
    }
    text = std::move(*read);
    return FileState::Read;
}

} // namespace

core::Expected<LoadedHooks> load_hooks(const HookLoadOptions& options) {
    LoadedHooks loaded;
    auto root = fs::RootDirectory::open(options.root);
    if (!root) {
        return std::unexpected(root.error());
    }
    std::vector<HookDirectory> directories;
    directories.reserve(hook_directories.size());
    for (const std::string_view relative : hook_directories) {
        if (auto opened =
                open_hook_directory(*root, relative, options.trusted_owner, loaded.warnings)) {
            directories.push_back(std::move(*opened));
        }
    }

    // The administrator's files replace the packaged ones with the same name.
    std::map<std::string, HookFile> files;
    for (const HookDirectory& directory : directories) {
        for (auto& [name, file] : list_hook_files(directory)) {
            files.insert_or_assign(name, file);
        }
    }

    for (const auto& [name, file] : files) { // std::map: ordered by file name
        if (is_disabling_link(file)) {
            continue;
        }
        std::string text;
        const auto state = read_hook_file(file, options.trusted_owner, text);
        if (!state) {
            return std::unexpected(state.error());
        }
        if (*state == FileState::Untrusted) {
            loaded.warnings.push_back(
                untrusted(root->shown(file.directory->relative + "/" + file.name)));
        }
        if (*state != FileState::Read) {
            continue;
        }
        auto hook = parse_hook({.file_name = name, .text = text});
        if (!hook) {
            if (options.invalid_is_error) {
                return std::unexpected(hook.error());
            }
            loaded.warnings.emplace_back(core::WarningCode::HookInvalidIgnored,
                                         std::vector<std::string>{name});
            continue;
        }
        loaded.hooks.push_back(std::move(*hook));
    }
    return loaded;
}

} // namespace kpb::hooks
