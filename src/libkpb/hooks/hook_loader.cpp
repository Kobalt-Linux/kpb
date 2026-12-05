// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_loader.hpp"

#include <cerrno>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <system_error>
#include <utility>

#include <sys/stat.h>

#include "hooks/hook_parser.hpp"

namespace kpb::hooks {

namespace {

constexpr std::string_view hook_extension = ".hook";
constexpr std::string_view disabled_target = "/dev/null";

core::Warning untrusted(const std::filesystem::path& path) {
    return core::Warning(core::WarningCode::HookUntrusted, {path.string()});
}

/// Write permission for anyone but the owner.
constexpr mode_t written_by_others = static_cast<mode_t>(S_IWGRP) | static_cast<mode_t>(S_IWOTH);

/// Owned by the trusted owner and not writable by group or others (D56).
/// Symlinks are followed: what matters is the file that will be read.
bool is_trusted(const std::filesystem::path& path, uid_t owner) {
    struct stat status{};
    return ::stat(path.c_str(), &status) == 0 && status.st_uid == owner &&
           (status.st_mode & written_by_others) == 0;
}

bool is_disabling_link(const std::filesystem::path& path) {
    std::error_code error;
    return std::filesystem::is_symlink(path, error) &&
           std::filesystem::read_symlink(path, error) == disabled_target && !error;
}

/// The *.hook entries of a directory, by file name. A missing directory has none;
/// an untrusted one is skipped with a warning.
std::map<std::string, std::filesystem::path> list_hook_files(const std::filesystem::path& directory,
                                                             uid_t owner,
                                                             std::vector<core::Warning>& warnings) {
    std::map<std::string, std::filesystem::path> files;
    std::error_code error;
    if (!std::filesystem::is_directory(directory, error)) {
        return files;
    }
    if (!is_trusted(directory, owner)) {
        warnings.push_back(untrusted(directory));
        return files;
    }
    for (const auto& entry : std::filesystem::directory_iterator(directory, error)) {
        const std::filesystem::path& path = entry.path();
        if (path.extension() == hook_extension) {
            files.emplace(path.filename().string(), path);
        }
    }
    return files;
}

core::Expected<std::string> read_text(const std::filesystem::path& file) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileReadFailed, {file.string(), std::to_string(errno)}));
    }
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

} // namespace

core::Expected<LoadedHooks> load_hooks(const HookLoadOptions& options) {
    LoadedHooks loaded;
    const std::filesystem::path system_directory = options.root / "usr" / "share" / "kpb" / "hooks";
    const std::filesystem::path admin_directory = options.root / "etc" / "kpb" / "hooks";

    // The administrator's files replace the packaged ones with the same name.
    auto files = list_hook_files(system_directory, options.trusted_owner, loaded.warnings);
    for (auto& [name, path] :
         list_hook_files(admin_directory, options.trusted_owner, loaded.warnings)) {
        files.insert_or_assign(name, std::move(path));
    }

    for (const auto& [name, path] : files) { // std::map: ordered by file name
        if (is_disabling_link(path)) {
            continue;
        }
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error)) {
            continue;
        }
        if (!is_trusted(path, options.trusted_owner)) {
            loaded.warnings.push_back(untrusted(path));
            continue;
        }

        const auto text = read_text(path);
        if (!text) {
            return std::unexpected(text.error());
        }
        auto hook = parse_hook({.file_name = name, .text = *text});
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
