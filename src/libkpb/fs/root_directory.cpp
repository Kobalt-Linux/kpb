// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/root_directory.hpp"

#include <array>
#include <cerrno>
#include <utility>

#include <fcntl.h>
#include <linux/openat2.h>
#include <sys/stat.h>
#include <unistd.h>

namespace kpb::fs {

namespace {

/// openat2() fails with EAGAIN when a rename races with a resolution that has to
/// stay below the root; trying again is the documented answer.
constexpr int attempts_on_race = 16;

std::uint64_t resolve_flags(Resolution resolution) {
    switch (resolution) {
    case Resolution::InRoot:
        return RESOLVE_IN_ROOT | RESOLVE_NO_MAGICLINKS;
    case Resolution::NoSymlinks:
        return RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS;
    }
    return RESOLVE_BENEATH | RESOLVE_NO_SYMLINKS;
}

std::unexpected<std::error_code> errno_error() {
    return std::unexpected(std::error_code(errno, std::generic_category()));
}

Opened open_at(int directory, std::string_view relative, int flags, Resolution resolution,
               mode_t mode) {
    const std::string name = relative.empty() ? std::string(".") : std::string(relative);
    open_how how{};
    how.flags = static_cast<std::uint64_t>(flags) | O_CLOEXEC;
    how.mode = (how.flags & O_CREAT) != 0 ? mode : 0;
    how.resolve = resolve_flags(resolution);
    for (int attempt = 0; attempt < attempts_on_race; ++attempt) {
        const int descriptor = ::openat2(directory, name.c_str(), &how, sizeof(how));
        if (descriptor >= 0) {
            return FileDescriptor(descriptor);
        }
        if (errno != EAGAIN) {
            break;
        }
    }
    return errno_error();
}

/// Splits "a/b/c" into "a/b" and "c".
std::pair<std::string_view, std::string_view> split_last(std::string_view relative) {
    const std::size_t slash = relative.rfind('/');
    if (slash == std::string_view::npos) {
        return {std::string_view{}, relative};
    }
    return {relative.substr(0, slash), relative.substr(slash + 1)};
}

} // namespace

RootDirectory::RootDirectory(FileDescriptor descriptor, std::filesystem::path path) noexcept
    : descriptor_(std::move(descriptor)), path_(std::move(path)) {}

core::Expected<RootDirectory> RootDirectory::open(const std::filesystem::path& root) {
    FileDescriptor descriptor(::open(root.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (!descriptor.is_open()) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileOpenFailed, {root.string(), std::to_string(errno)}));
    }
    return RootDirectory(std::move(descriptor), root);
}

const std::filesystem::path& RootDirectory::path() const noexcept {
    return path_;
}

std::filesystem::path RootDirectory::shown(std::string_view relative) const {
    return path_ / relative;
}

Opened RootDirectory::open_below(std::string_view relative, int flags, Resolution resolution,
                                 mode_t mode) const {
    return open_at(descriptor_.get(), relative, flags, resolution, mode);
}

std::expected<ParentDirectory, std::error_code>
RootDirectory::open_parent(std::string_view relative, Resolution resolution) const {
    const auto [parent, name] = split_last(relative);
    if (name.empty() || name == "." || name == "..") {
        return std::unexpected(std::make_error_code(std::errc::invalid_argument));
    }
    auto directory = open_below(parent, O_RDONLY | O_DIRECTORY, resolution);
    if (!directory) {
        return std::unexpected(directory.error());
    }
    return ParentDirectory{.directory = std::move(*directory), .name = std::string(name)};
}

Opened RootDirectory::make_directories(std::string_view relative, mode_t mode,
                                       Resolution resolution) const {
    std::size_t end = 0;
    while (end != std::string_view::npos) {
        end = relative.find('/', end + 1);
        const std::string_view level = relative.substr(0, end);
        auto parent = open_parent(level, resolution);
        if (!parent) {
            return std::unexpected(parent.error());
        }
        if (::mkdirat(parent->directory.get(), parent->name.c_str(), mode) == 0) {
            // The umask may have taken bits away.
            auto created = open_at(parent->directory.get(), parent->name,
                                   O_RDONLY | O_DIRECTORY | O_NOFOLLOW, resolution, 0);
            if (!created || ::fchmod(created->get(), mode) != 0) {
                return created ? errno_error() : std::unexpected(created.error());
            }
        } else if (errno != EEXIST) {
            return errno_error();
        }
    }
    return open_below(relative, O_RDONLY | O_DIRECTORY, resolution);
}

core::Expected<std::optional<std::string>> read_text_below(const RootDirectory& root,
                                                           std::string_view relative) {
    auto opened = root.open_below(relative, O_RDONLY | O_NONBLOCK, Resolution::InRoot);
    if (!opened) {
        if (opened.error().value() == ENOENT) {
            return std::nullopt;
        }
        return std::unexpected(
            core::Error(core::ErrorCode::FileReadFailed,
                        {root.shown(relative).string(), std::to_string(opened.error().value())}));
    }
    std::string text;
    std::array<char, 65536> buffer{};
    while (true) {
        const ssize_t count = ::read(opened->get(), buffer.data(), buffer.size());
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return std::unexpected(
                core::Error(core::ErrorCode::FileReadFailed,
                            {root.shown(relative).string(), std::to_string(errno)}));
        }
        if (count == 0) {
            return text;
        }
        text.append(buffer.data(), static_cast<std::size_t>(count));
    }
}

std::filesystem::path path_through(const FileDescriptor& directory, std::string_view name) {
    std::filesystem::path path = "/proc/self/fd/" + std::to_string(directory.get());
    if (!name.empty()) {
        path /= name;
    }
    return path;
}

} // namespace kpb::fs
