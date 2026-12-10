// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/account_setup.hpp"

#include <string>

#include "accounts/account_files.hpp"
#include "accounts/account_files_lock.hpp"
#include "accounts/system_id_ranges.hpp"
#include "accounts/sysusers_application.hpp"

namespace kpb::accounts {

core::Expected<void> create_missing_accounts(const fs::RootDirectory& root,
                                             std::span<const SysusersEntry> entries) {
    constexpr mode_t etc_mode = 0755;
    if (auto etc = root.make_directories("etc", etc_mode, fs::Resolution::InRoot); !etc) {
        return std::unexpected(
            core::Error(core::ErrorCode::DirectoryCreationFailed,
                        {root.shown("etc").string(), std::to_string(etc.error().value())}));
    }
    const auto lock = AccountFilesLock::acquire(root);
    if (!lock) {
        return std::unexpected(lock.error());
    }
    const auto ranges = read_system_id_ranges(root);
    if (!ranges) {
        return std::unexpected(ranges.error());
    }
    auto files = AccountFiles::load(root);
    if (!files) {
        return std::unexpected(files.error());
    }
    if (auto applied = apply_sysusers(*files, entries, *ranges); !applied) {
        return applied;
    }
    return files->save();
}

} // namespace kpb::accounts
