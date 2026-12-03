// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <vector>

#include "accounts/account_files.hpp"
#include "accounts/sysusers_entry.hpp"
#include "core/error.hpp"
#include "core/expected.hpp"
#include "core/warning.hpp"
#include "transaction/inspected_package.hpp"

namespace kpb::transaction {

/// The sysusers.d lines of every package in a transaction.
struct DeclaredAccounts {
    std::vector<accounts::SysusersEntry> entries;
    std::vector<core::Warning> warnings;
};

/// Reads the sysusers.d files kept by inspect_package() (D105).
[[nodiscard]] core::Expected<DeclaredAccounts>
read_declared_accounts(std::span<const InspectedPackage> packages);

/// Step 5 (D15): every owner and group in the packages' .FILES must exist in the
/// root's account files or be declared in `declared`. root:root is built in
/// (D31). Returns UnknownUser and UnknownGroup problems.
[[nodiscard]] std::vector<core::Error>
check_owners(std::span<const InspectedPackage> packages, const accounts::AccountFiles& files,
             std::span<const accounts::SysusersEntry> declared);

} // namespace kpb::transaction
