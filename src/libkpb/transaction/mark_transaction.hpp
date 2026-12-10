// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "db/install_reason.hpp"
#include "transaction/transaction_result.hpp"

namespace kpb::transaction {

/// What `kpb mark <name...> --explicit|--deps` asks for (D42).
struct MarkOptions {
    std::filesystem::path root = "/";
    std::vector<std::string> names; ///< In command line order.
    db::InstallReason reason = db::InstallReason::Explicit;
    std::string command; ///< The command line, for the history.
};

/// Changes why packages are installed, under the lock, as one transaction with
/// action "mark" in the history (D54). Packages that already have the reason
/// are left out; if none changes, nothing is recorded and the id is 0. No file
/// changes, so no hook runs.
///
/// Fails with PackageNotFound, TransactionDuplicatePackage or LockBusy.
[[nodiscard]] core::Expected<TransactionResult> mark_packages(const MarkOptions& options);

} // namespace kpb::transaction
