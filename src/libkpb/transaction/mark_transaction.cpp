// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/mark_transaction.hpp"

#include <algorithm>
#include <utility>

#include "db/package_store.hpp"
#include "db/sql_transaction.hpp"
#include "db/transaction_item.hpp"
#include "transaction/database_checkpoint.hpp"
#include "transaction/transaction_history.hpp"
#include "transaction/transaction_session.hpp"

namespace kpb::transaction {

namespace {

/// One item per package whose reason changes.
core::Expected<std::vector<db::TransactionItem>> plan_items(db::PackageStore& store,
                                                            const MarkOptions& options) {
    std::vector<db::TransactionItem> items;
    for (auto name = options.names.begin(); name != options.names.end(); ++name) {
        if (std::find(options.names.begin(), name, *name) != name) {
            return std::unexpected(
                core::Error(core::ErrorCode::TransactionDuplicatePackage, {*name}));
        }
        auto found = store.find(*name);
        if (!found) {
            return std::unexpected(found.error());
        }
        if (!*found) {
            return std::unexpected(core::Error(core::ErrorCode::PackageNotFound, {*name}));
        }
        if ((*found)->reason != options.reason) {
            items.push_back({.action = db::TransactionAction::Mark,
                             .name = *name,
                             .old_version = std::nullopt,
                             .new_version = std::nullopt,
                             .old_reason = (*found)->reason,
                             .new_reason = options.reason});
        }
    }
    return items;
}

core::Expected<void> apply(db::Database& database, TransactionHistory& history,
                           std::span<const db::TransactionItem> items, db::InstallReason reason) {
    db::PackageStore store(database);
    auto sql = db::SqlTransaction::begin(database);
    if (!sql) {
        return std::unexpected(sql.error());
    }
    for (const db::TransactionItem& item : items) {
        if (auto set = store.set_reason(item.name, reason); !set) {
            return set;
        }
    }
    if (auto done = history.record_done({}); !done) {
        return done;
    }
    return sql->commit();
}

} // namespace

core::Expected<TransactionResult> mark_packages(const MarkOptions& options) {
    auto session = TransactionSession::open(options.root);
    if (!session) {
        return std::unexpected(session.error());
    }
    TransactionResult result{.transaction_id = 0, .warnings = session->take_warnings()};
    db::PackageStore store(session->database());
    auto items = plan_items(store, options);
    if (!items) {
        return std::unexpected(items.error());
    }
    if (items->empty()) {
        return result;
    }

    auto history =
        TransactionHistory::begin(session->database(), {.text = options.command}, *items);
    if (!history) {
        return std::unexpected(history.error());
    }
    if (auto applied = apply(session->database(), *history, *items, options.reason); !applied) {
        [[maybe_unused]] const auto recorded = history->record_failed();
        return std::unexpected(applied.error());
    }
    result.transaction_id = history->id();
    if (auto warning = checkpoint_after_commit(session->database())) {
        result.warnings.push_back(std::move(*warning));
    }
    return result;
}

} // namespace kpb::transaction
