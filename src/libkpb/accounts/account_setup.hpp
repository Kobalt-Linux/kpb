// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>

#include "accounts/sysusers_entry.hpp"
#include "core/expected.hpp"
#include "fs/root_directory.hpp"

namespace kpb::accounts {

/// Creates the accounts declared by sysusers.d entries in a root (step 7 of the
/// installation, docs/arquitetura.md), the way transactions use it:
///
/// 1. "<root>/etc" is created with mode 0755 if it is missing (D98);
/// 2. the account files lock is taken (D53);
/// 3. the ID ranges are read from "<root>/etc/login.defs" (D31);
/// 4. the missing accounts are added and the changed files saved atomically.
/// Everything is reached inside the root only (D15, D181).
[[nodiscard]] core::Expected<void> create_missing_accounts(const fs::RootDirectory& root,
                                                           std::span<const SysusersEntry> entries);

} // namespace kpb::accounts
