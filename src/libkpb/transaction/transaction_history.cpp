// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/transaction_history.hpp"

#include <utility>

#include "db/sql_transaction.hpp"
#include "transaction/transaction_session.hpp"

namespace kpb::transaction {

core::Expected<TransactionHistory>
TransactionHistory::begin(db::Database& database, const Command& command,
                          std::span<const db::TransactionItem> items) {
    db::TransactionLog log(database);
    auto sql = db::SqlTransaction::begin(database);
    if (!sql) {
        return std::unexpected(sql.error());
    }
    auto id = log.begin(command.text, command.break_deps, items, TransactionSession::now());
    if (!id) {
        return std::unexpected(id.error());
    }
    if (auto committed = sql->commit(); !committed) {
        return std::unexpected(committed.error());
    }
    return TransactionHistory(log, *id);
}

core::Expected<void> TransactionHistory::record_done(std::span<const std::string> hooks) {
    if (auto finished = log_.finish(id_, db::TransactionStatus::Done, TransactionSession::now());
        !finished) {
        return finished;
    }
    return log_.add_pending_hooks(id_, hooks);
}

core::Expected<void> TransactionHistory::record_failed() {
    return log_.finish(id_, db::TransactionStatus::Failed, TransactionSession::now());
}

std::int64_t TransactionHistory::id() const noexcept {
    return id_;
}

db::TransactionLog& TransactionHistory::log() noexcept {
    return log_;
}

TransactionHistory::TransactionHistory(db::TransactionLog log, std::int64_t id) noexcept
    : log_(log), id_(id) {}

} // namespace kpb::transaction
