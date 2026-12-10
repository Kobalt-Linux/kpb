// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/transaction_log.hpp"

#include <optional>
#include <string>
#include <utility>

#include "db/column_codes.hpp"
#include "db/sqlite_statement.hpp"

namespace kpb::db {

namespace {

std::unexpected<core::Error> invalid_value(std::string_view column, std::string value) {
    return std::unexpected(core::Error(core::ErrorCode::DatabaseInvalidValue,
                                       {std::string(column), std::move(value)}));
}

std::unexpected<core::Error> transaction_not_found(std::int64_t id) {
    return std::unexpected(core::Error(core::ErrorCode::TransactionNotFound, {std::to_string(id)}));
}

void bind_optional_reason(SqliteStatement& statement, int index,
                          std::optional<InstallReason> reason) {
    if (reason) {
        statement.bind_text(index, to_column_text(*reason));
    } else {
        statement.bind_null(index);
    }
}

core::Expected<std::optional<InstallReason>> optional_reason(const SqliteStatement& row, int index,
                                                             std::string_view column) {
    if (row.column_is_null(index)) {
        return std::nullopt;
    }
    const std::string text = row.column_text(index);
    const auto reason = install_reason_from_column(text);
    if (!reason) {
        return invalid_value(column, text);
    }
    return reason;
}

} // namespace

TransactionLog::TransactionLog(Database& database) noexcept : connection_(database.connection_) {}

core::Expected<std::int64_t> TransactionLog::begin(std::string_view command, bool break_deps,
                                                   std::span<const TransactionItem> items,
                                                   std::int64_t started_at) {
    auto transaction = SqliteStatement::prepare(
        connection_, "INSERT INTO transactions (started_at, command, break_deps, status)"
                     " VALUES (?1, ?2, ?3, 'running')");
    if (!transaction) {
        return std::unexpected(transaction.error());
    }
    transaction->bind_integer(1, started_at);
    transaction->bind_text(2, command);
    transaction->bind_integer(3, break_deps ? 1 : 0);
    if (auto inserted = transaction->run(); !inserted) {
        return std::unexpected(inserted.error());
    }
    const std::int64_t id = connection_.last_insert_id();

    auto item_statement = SqliteStatement::prepare(
        connection_, "INSERT INTO transaction_items (transaction_id, action, name, old_version,"
                     " new_version, old_reason, new_reason) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)");
    if (!item_statement) {
        return std::unexpected(item_statement.error());
    }
    for (const TransactionItem& item : items) {
        item_statement->bind_integer(1, id);
        item_statement->bind_text(2, to_column_text(item.action));
        item_statement->bind_text(3, item.name);
        item_statement->bind_optional_text(4, item.old_version);
        item_statement->bind_optional_text(5, item.new_version);
        bind_optional_reason(*item_statement, 6, item.old_reason);
        bind_optional_reason(*item_statement, 7, item.new_reason);
        if (auto inserted = item_statement->run(); !inserted) {
            return std::unexpected(inserted.error());
        }
        item_statement->reset();
    }
    return id;
}

core::Expected<void> TransactionLog::finish(std::int64_t id, TransactionStatus status,
                                            std::int64_t finished_at) {
    auto statement = SqliteStatement::prepare(
        connection_, "UPDATE transactions SET status = ?2, finished_at = ?3 "
                     "WHERE id = ?1 AND status = 'running'");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_integer(1, id);
    statement->bind_text(2, to_column_text(status));
    statement->bind_integer(3, finished_at);
    if (auto updated = statement->run(); !updated) {
        return updated;
    }
    if (connection_.changed_rows() > 0) {
        return {};
    }
    auto exists = SqliteStatement::prepare(connection_, "SELECT 1 FROM transactions WHERE id = ?1");
    if (!exists) {
        return std::unexpected(exists.error());
    }
    exists->bind_integer(1, id);
    auto found = exists->step();
    if (!found) {
        return std::unexpected(found.error());
    }
    return *found ? core::Expected<void>{} : transaction_not_found(id);
}

core::Expected<void> TransactionLog::add_pending_hooks(std::int64_t id,
                                                       std::span<const std::string> hooks) {
    auto statement = SqliteStatement::prepare(
        connection_,
        "INSERT INTO transaction_hooks (transaction_id, hook, status) VALUES (?1, ?2, 'pending')");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    for (const std::string& hook : hooks) {
        statement->bind_integer(1, id);
        statement->bind_text(2, hook);
        if (auto inserted = statement->run(); !inserted) {
            return inserted;
        }
        statement->reset();
    }
    return {};
}

core::Expected<void> TransactionLog::set_hook_status(std::int64_t id, std::string_view hook,
                                                     HookStatus status) {
    auto statement = SqliteStatement::prepare(
        connection_,
        "UPDATE transaction_hooks SET status = ?3 WHERE transaction_id = ?1 AND hook = ?2");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_integer(1, id);
    statement->bind_text(2, hook);
    statement->bind_text(3, to_column_text(status));
    if (auto updated = statement->run(); !updated) {
        return updated;
    }
    if (connection_.changed_rows() == 0) {
        return transaction_not_found(id);
    }
    return {};
}

core::Expected<std::vector<TransactionEntry>> TransactionLog::history() {
    return read_entries("");
}

core::Expected<std::vector<TransactionEntry>> TransactionLog::find_running() {
    return read_entries(" WHERE status = 'running'");
}

core::Expected<std::optional<TransactionStatus>> TransactionLog::last_status() {
    auto entries = read_entries(" WHERE id = (SELECT max(id) FROM transactions)");
    if (!entries) {
        return std::unexpected(entries.error());
    }
    if (entries->empty()) {
        return std::nullopt;
    }
    return entries->front().status;
}

core::Expected<std::vector<PendingHook>> TransactionLog::find_pending_hooks() {
    auto statement = SqliteStatement::prepare(
        connection_, "SELECT transaction_id, hook FROM transaction_hooks"
                     " WHERE status = 'pending' ORDER BY transaction_id, hook");
    if (!statement) {
        return std::unexpected(statement.error());
    }

    std::vector<PendingHook> hooks;
    while (true) {
        const auto has_row = statement->step();
        if (!has_row) {
            return std::unexpected(has_row.error());
        }
        if (!*has_row) {
            return hooks;
        }
        hooks.push_back(
            {.transaction_id = statement->column_integer(0), .hook = statement->column_text(1)});
    }
}

core::Expected<std::vector<TransactionEntry>>
TransactionLog::read_entries(std::string_view where_clause) {
    const std::string sql =
        "SELECT id, started_at, finished_at, command, break_deps, status FROM transactions" +
        std::string(where_clause) + " ORDER BY id";
    auto statement = SqliteStatement::prepare(connection_, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }

    std::vector<TransactionEntry> entries;
    while (true) {
        const auto has_row = statement->step();
        if (!has_row) {
            return std::unexpected(has_row.error());
        }
        if (!*has_row) {
            break;
        }
        const std::string status_text = statement->column_text(5);
        const auto status = transaction_status_from_column(status_text);
        if (!status) {
            return invalid_value("transactions.status", status_text);
        }
        entries.push_back({.id = statement->column_integer(0),
                           .started_at = statement->column_integer(1),
                           .finished_at = statement->column_is_null(2)
                                              ? std::nullopt
                                              : std::optional(statement->column_integer(2)),
                           .command = statement->column_text(3),
                           .break_deps = statement->column_integer(4) != 0,
                           .status = *status,
                           .items = {}});
    }

    for (TransactionEntry& entry : entries) {
        if (auto read = read_items(entry); !read) {
            return std::unexpected(read.error());
        }
    }
    return entries;
}

core::Expected<void> TransactionLog::read_items(TransactionEntry& entry) {
    auto statement = SqliteStatement::prepare(
        connection_, "SELECT action, name, old_version, new_version, old_reason, new_reason"
                     " FROM transaction_items WHERE transaction_id = ?1 ORDER BY rowid");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_integer(1, entry.id);

    while (true) {
        const auto has_row = statement->step();
        if (!has_row) {
            return std::unexpected(has_row.error());
        }
        if (!*has_row) {
            return {};
        }
        const std::string action_text = statement->column_text(0);
        const auto action = transaction_action_from_column(action_text);
        if (!action) {
            return invalid_value("transaction_items.action", action_text);
        }
        auto old_reason = optional_reason(*statement, 4, "transaction_items.old_reason");
        auto new_reason = optional_reason(*statement, 5, "transaction_items.new_reason");
        if (!old_reason) {
            return std::unexpected(old_reason.error());
        }
        if (!new_reason) {
            return std::unexpected(new_reason.error());
        }
        entry.items.push_back({.action = *action,
                               .name = statement->column_text(1),
                               .old_version = statement->column_optional_text(2),
                               .new_version = statement->column_optional_text(3),
                               .old_reason = *old_reason,
                               .new_reason = *new_reason});
    }
}

} // namespace kpb::db
