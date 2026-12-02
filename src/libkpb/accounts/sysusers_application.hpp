// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>

#include "accounts/account_files.hpp"
#include "accounts/system_id_ranges.hpp"
#include "accounts/sysusers_entry.hpp"
#include "core/expected.hpp"

namespace kpb::accounts {

/// Creates the accounts that `entries` declare and `files` does not have yet
/// (docs/spec/pacote.md, D96, D97). Groups come first, then users, then
/// memberships, whatever the order of the lines.
///
/// - An account whose name already exists is left as it is.
/// - A fixed ID already taken by another account is an error.
/// - Automatic IDs are taken from the top of `ranges` downwards, skipping used
///   ones; a user and its same-name group share a number when both are automatic.
///
/// Only `files` changes: the caller saves it under the account files lock.
[[nodiscard]] core::Expected<void> apply_sysusers(AccountFiles& files,
                                                  std::span<const SysusersEntry> entries,
                                                  const SystemIdRanges& ranges);

} // namespace kpb::accounts
