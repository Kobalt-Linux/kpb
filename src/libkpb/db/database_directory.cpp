// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/database_directory.hpp"

#include <cerrno>
#include <string>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace kpb::db {

namespace {

constexpr std::string_view relative_directory = "var/lib/kpb";
constexpr mode_t mode_0755 = 0755;
constexpr mode_t written_by_others = S_IWGRP | S_IWOTH;

core::Expected<void> check_ownership(const fs::FileDescriptor& directory,
                                     const std::filesystem::path& shown) {
    struct stat status{};
    if (::fstat(directory.get(), &status) != 0) {
        return std::unexpected(core::Error(core::ErrorCode::DirectoryCreationFailed,
                                           {shown.string(), std::to_string(errno)}));
    }
    if (status.st_uid != ::geteuid() || (status.st_mode & written_by_others) != 0) {
        return std::unexpected(
            core::Error(core::ErrorCode::DatabaseDirectoryUnsafe, {shown.string()}));
    }
    return {};
}

} // namespace

DatabaseDirectory::DatabaseDirectory(fs::FileDescriptor descriptor,
                                     std::filesystem::path shown) noexcept
    : descriptor_(std::move(descriptor)), shown_(std::move(shown)) {}

core::Expected<DatabaseDirectory> DatabaseDirectory::prepare(const fs::RootDirectory& root) {
    const std::filesystem::path shown = root.shown(relative_directory);
    auto opened = root.make_directories(relative_directory, mode_0755, fs::Resolution::InRoot);
    if (!opened) {
        return std::unexpected(
            core::Error(core::ErrorCode::DirectoryCreationFailed,
                        {shown.string(), std::to_string(opened.error().value())}));
    }
    if (auto owned = check_ownership(*opened, shown); !owned) {
        return std::unexpected(owned.error());
    }
    return DatabaseDirectory(std::move(*opened), shown);
}

core::Expected<DatabaseDirectory> DatabaseDirectory::open_existing(const fs::RootDirectory& root) {
    const std::filesystem::path shown = root.shown(relative_directory);
    auto opened =
        root.open_below(relative_directory, O_RDONLY | O_DIRECTORY, fs::Resolution::InRoot);
    if (!opened) {
        if (opened.error().value() == ENOENT) {
            return std::unexpected(
                core::Error(core::ErrorCode::DatabaseNotFound, {(shown / "kpb.db").string()}));
        }
        return std::unexpected(
            core::Error(core::ErrorCode::FileOpenFailed,
                        {shown.string(), std::to_string(opened.error().value())}));
    }
    return DatabaseDirectory(std::move(*opened), shown);
}

DatabaseFile DatabaseDirectory::file(std::string_view name) const {
    return {.access = fs::path_through(descriptor_, name), .shown = shown_ / name};
}

const fs::FileDescriptor& DatabaseDirectory::descriptor() const noexcept {
    return descriptor_;
}

} // namespace kpb::db
