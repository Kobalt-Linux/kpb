// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/transaction_session.hpp"

#include <chrono>
#include <string>
#include <utility>

#include "db/database_directory.hpp"
#include "db/database_paths.hpp"
#include "db/sql_transaction.hpp"
#include "db/transaction_log.hpp"

namespace kpb::transaction {

namespace {

/// D118: reports what an interrupted run left behind, then settles it.
core::Expected<std::vector<core::Warning>> settle_interrupted(db::Database& database) {
    db::TransactionLog log(database);
    auto running = log.find_running();
    auto pending = log.find_pending_hooks();
    if (!running || !pending) {
        return std::unexpected(!running ? running.error() : pending.error());
    }
    if (running->empty() && pending->empty()) {
        return std::vector<core::Warning>{};
    }

    auto sql = db::SqlTransaction::begin(database);
    if (!sql) {
        return std::unexpected(sql.error());
    }
    std::vector<core::Warning> warnings;
    for (const db::TransactionEntry& entry : *running) {
        if (auto finished =
                log.finish(entry.id, db::TransactionStatus::Failed, TransactionSession::now());
            !finished) {
            return std::unexpected(finished.error());
        }
        warnings.emplace_back(core::WarningCode::InterruptedTransaction,
                              std::vector<std::string>{std::to_string(entry.id)});
    }
    for (const db::PendingHook& hook : *pending) {
        if (auto saved =
                log.set_hook_status(hook.transaction_id, hook.hook, db::HookStatus::Failed);
            !saved) {
            return std::unexpected(saved.error());
        }
        warnings.emplace_back(
            core::WarningCode::PendingHookNotRun,
            std::vector<std::string>{std::to_string(hook.transaction_id), hook.hook});
    }
    if (auto committed = sql->commit(); !committed) {
        return std::unexpected(committed.error());
    }
    return warnings;
}

} // namespace

core::Expected<TransactionSession> TransactionSession::open(const std::filesystem::path& root) {
    auto opened_root = fs::RootDirectory::open(root);
    if (!opened_root) {
        return std::unexpected(opened_root.error());
    }
    auto directory = db::DatabaseDirectory::prepare(*opened_root);
    if (!directory) {
        return std::unexpected(directory.error());
    }
    auto lock = db::TransactionLock::acquire(*directory);
    if (!lock) {
        return std::unexpected(lock.error());
    }
    auto database = db::Database::open_for_writing(std::move(*directory), *lock);
    if (!database) {
        return std::unexpected(database.error());
    }
    auto warnings = settle_interrupted(*database);
    if (!warnings) {
        return std::unexpected(warnings.error());
    }
    return TransactionSession(std::move(*opened_root), std::move(*lock), std::move(*database),
                              std::move(*warnings));
}

TransactionSession::TransactionSession(fs::RootDirectory root, db::TransactionLock lock,
                                       db::Database database,
                                       std::vector<core::Warning> warnings) noexcept
    : root_(std::move(root)), lock_(std::move(lock)), database_(std::move(database)),
      warnings_(std::move(warnings)) {}

const fs::RootDirectory& TransactionSession::root() const noexcept {
    return root_;
}

db::Database& TransactionSession::database() noexcept {
    return database_;
}

std::vector<core::Warning> TransactionSession::take_warnings() {
    return std::move(warnings_);
}

std::int64_t TransactionSession::now() {
    return std::chrono::duration_cast<std::chrono::seconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

} // namespace kpb::transaction
