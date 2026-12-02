// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/account_setup.hpp"

#include <string>
#include <system_error>

#include "accounts/account_files.hpp"
#include "accounts/account_files_lock.hpp"
#include "accounts/system_id_ranges.hpp"
#include "accounts/sysusers_application.hpp"

namespace kpb::accounts {

namespace {

constexpr auto etc_mode = std::filesystem::perms::owner_all | std::filesystem::perms::group_read |
                          std::filesystem::perms::group_exec | std::filesystem::perms::others_read |
                          std::filesystem::perms::others_exec;

core::Expected<void> ensure_etc_directory(const std::filesystem::path& etc) {
    std::error_code error;
    if (std::filesystem::create_directory(etc, error)) {
        std::filesystem::permissions(etc, etc_mode, std::filesystem::perm_options::replace, error);
    }
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::DirectoryCreationFailed,
                                           {etc.string(), std::to_string(error.value())}));
    }
    return {};
}

} // namespace

core::Expected<void> create_missing_accounts(const std::filesystem::path& root,
                                             std::span<const SysusersEntry> entries) {
    const std::filesystem::path etc = root / "etc";
    if (auto ensured = ensure_etc_directory(etc); !ensured) {
        return ensured;
    }
    const auto lock = AccountFilesLock::acquire(etc);
    if (!lock) {
        return std::unexpected(lock.error());
    }
    const auto ranges = read_system_id_ranges(etc);
    if (!ranges) {
        return std::unexpected(ranges.error());
    }
    auto files = AccountFiles::load(etc);
    if (!files) {
        return std::unexpected(files.error());
    }
    if (auto applied = apply_sysusers(*files, entries, *ranges); !applied) {
        return applied;
    }
    return files->save();
}

} // namespace kpb::accounts
