// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/database_directory.hpp"

#include <array>
#include <string>
#include <system_error>

namespace kpb::db {

namespace {

constexpr auto mode_0755 = std::filesystem::perms::owner_all | std::filesystem::perms::group_read |
                           std::filesystem::perms::group_exec |
                           std::filesystem::perms::others_read |
                           std::filesystem::perms::others_exec;

std::unexpected<core::Error> creation_failed(const std::filesystem::path& directory,
                                             const std::error_code& error) {
    return std::unexpected(core::Error(core::ErrorCode::DirectoryCreationFailed,
                                       {directory.string(), std::to_string(error.value())}));
}

core::Expected<void> ensure_directory(const std::filesystem::path& directory) {
    std::error_code error;
    const bool created = std::filesystem::create_directory(directory, error);
    if (error) {
        return creation_failed(directory, error);
    }
    if (!created) {
        // Something already exists there; it has to be a directory.
        if (!std::filesystem::is_directory(directory, error)) {
            return creation_failed(directory, std::make_error_code(std::errc::not_a_directory));
        }
        return {};
    }

    std::filesystem::permissions(directory, mode_0755, std::filesystem::perm_options::replace,
                                 error);
    if (error) {
        return creation_failed(directory, error);
    }
    return {};
}

} // namespace

core::Expected<void> prepare_database_directory(const std::filesystem::path& root) {
    constexpr std::array<const char*, 3> levels = {"var", "lib", "kpb"};

    std::filesystem::path current = root;
    for (const char* level : levels) {
        current /= level;
        if (auto ensured = ensure_directory(current); !ensured) {
            return ensured;
        }
    }
    return {};
}

} // namespace kpb::db
