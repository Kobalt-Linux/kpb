// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>

#include "core/expected.hpp"
#include "db/sqlite_connection.hpp"
#include "db/transaction_lock.hpp"

namespace kpb::db {

/// The local package database (docs/spec/banco-local.md): SQLite in WAL mode with
/// synchronous = FULL (D11), readable without root (D12).
class Database {
public:
    /// Opens or creates the database and migrates it to the current schema.
    ///
    /// Writing requires the transaction lock, so a TransactionLock must be shown.
    /// The database, -wal and -shm files are left with mode 0644 so that users
    /// without root can read them (D12).
    [[nodiscard]] static core::Expected<Database>
    open_for_writing(const std::filesystem::path& file, const TransactionLock& lock);

    /// Opens an existing database without writing to it. The schema must be exactly
    /// the current one: an older database needs a migration, which only a writer
    /// may do, and a newer one may hold data this build does not understand.
    [[nodiscard]] static core::Expected<Database> open_read_only(const std::filesystem::path& file);

    [[nodiscard]] std::int64_t schema_version() const noexcept;

    /// Empties the -wal file while keeping it on disk (end of every transaction, D54).
    [[nodiscard]] core::Expected<void> checkpoint();

private:
    // Only the db module reaches the SQLite connection.
    friend class PackageStore;
    friend class SqlTransaction;
    friend class TransactionLog;

    Database(SqliteConnection connection, std::int64_t schema_version) noexcept;

    SqliteConnection connection_;
    std::int64_t schema_version_;
};

} // namespace kpb::db
