// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/expected.hpp"
#include "db/database.hpp"
#include "db/hook_status.hpp"
#include "db/pending_hook.hpp"
#include "db/transaction_entry.hpp"
#include "db/transaction_item.hpp"
#include "db/transaction_status.hpp"

namespace kpb::db {

/// The history of KPB transactions: the transactions, transaction_items and
/// transaction_hooks tables (docs/spec/banco-local.md).
///
/// Times are passed in by the caller as Unix time, so that the log never reads
/// the clock itself. Like PackageStore, writing methods do not commit.
class TransactionLog {
public:
    explicit TransactionLog(Database& database) noexcept;

    // --- writing -----------------------------------------------------------

    /// Records a transaction as running, with its items (D46). Returns its id.
    [[nodiscard]] core::Expected<std::int64_t> begin(std::string_view command, bool break_deps,
                                                     std::span<const TransactionItem> items,
                                                     std::int64_t started_at);

    /// Marks a running transaction as done or failed. One already finished is left
    /// as it is, so a done transaction never turns failed (D190).
    [[nodiscard]] core::Expected<void> finish(std::int64_t id, TransactionStatus status,
                                              std::int64_t finished_at);

    /// Records the PostTransaction hooks that are about to run as pending (D30).
    [[nodiscard]] core::Expected<void> add_pending_hooks(std::int64_t id,
                                                         std::span<const std::string> hooks);

    [[nodiscard]] core::Expected<void> set_hook_status(std::int64_t id, std::string_view hook,
                                                       HookStatus status);

    // --- reading -----------------------------------------------------------

    /// Every transaction with its items, oldest first (`kpb history`).
    [[nodiscard]] core::Expected<std::vector<TransactionEntry>> history();

    /// Transactions still marked as running. Found while the lock is free, they
    /// were interrupted (D18).
    [[nodiscard]] core::Expected<std::vector<TransactionEntry>> find_running();

    /// The status of the latest transaction, or nullopt if there is none.
    [[nodiscard]] core::Expected<std::optional<TransactionStatus>> last_status();

    /// Hooks still marked as pending. Found while the lock is free, they never ran (D30).
    [[nodiscard]] core::Expected<std::vector<PendingHook>> find_pending_hooks();

private:
    [[nodiscard]] core::Expected<std::vector<TransactionEntry>>
    read_entries(std::string_view where_clause);

    [[nodiscard]] core::Expected<void> read_items(TransactionEntry& entry);

    SqliteConnection& connection_;
};

} // namespace kpb::db
