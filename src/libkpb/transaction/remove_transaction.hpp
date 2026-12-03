// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <vector>

#include "core/error.hpp"
#include "core/expected.hpp"
#include "core/warning.hpp"
#include "db/package_record.hpp"
#include "db/transaction_item.hpp"
#include "hooks/hook.hpp"
#include "hooks/package_change.hpp"
#include "transaction/hook_phase.hpp"
#include "transaction/remove_options.hpp"
#include "transaction/transaction_history.hpp"
#include "transaction/transaction_result.hpp"
#include "transaction/transaction_session.hpp"

namespace kpb::transaction {

/// Removes installed packages (docs/arquitetura.md, section 5.2, D45).
///
/// Like InstallTransaction, plan() checks without changing anything and
/// execute() does the work; the lock is held in between.
class RemoveTransaction {
public:
    /// Fails if a package is not installed (PackageNotFound) or named twice
    /// (TransactionDuplicatePackage), if the lock is busy, or if an installed
    /// hook is invalid. Dependents that would break are problems().
    [[nodiscard]] static core::Expected<RemoveTransaction> plan(RemoveOptions options);

    /// The packages to remove, in execution order: dependents first (D116).
    [[nodiscard]] const std::vector<db::TransactionItem>& items() const noexcept;
    [[nodiscard]] const std::vector<core::Error>& problems() const noexcept;
    [[nodiscard]] const std::vector<core::Warning>& warnings() const noexcept;

    /// Steps 3 to 8. Can be called once.
    [[nodiscard]] core::Expected<TransactionResult> execute();

private:
    RemoveTransaction(RemoveOptions options, TransactionSession session);

    [[nodiscard]] core::Expected<void> find_packages();
    [[nodiscard]] core::Expected<void> check();

    [[nodiscard]] core::Expected<void> apply(TransactionHistory& history);
    [[nodiscard]] core::Expected<void> run_pre_steps();
    [[nodiscard]] core::Expected<void> remove_from_disk();
    [[nodiscard]] core::Expected<void> record(TransactionHistory& history);
    [[nodiscard]] core::Expected<void> run_post_steps(TransactionHistory& history);

    [[nodiscard]] std::vector<hooks::PackageChange> package_changes() const;

    RemoveOptions options_;
    TransactionSession session_;
    std::vector<db::PackageRecord> packages_; ///< In execution order.
    std::vector<db::TransactionItem> items_;  ///< Same order as packages_.
    std::vector<hooks::Hook> hooks_before_;
    std::vector<FiredHook> hooks_after_;
    std::vector<core::Error> problems_;
    std::vector<core::Warning> warnings_;
    bool executed_ = false;
};

} // namespace kpb::transaction
