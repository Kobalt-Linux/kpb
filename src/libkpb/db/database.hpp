// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>

#include "core/expected.hpp"
#include "db/database_directory.hpp"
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
    [[nodiscard]] static core::Expected<Database> open_for_writing(DatabaseDirectory directory,
                                                                   const TransactionLock& lock);

    /// Opens an existing database without writing to it. The schema must be exactly
    /// the current one: an older database needs a migration, which only a writer
    /// may do, and a newer one may hold data this build does not understand.
    [[nodiscard]] static core::Expected<Database> open_read_only(DatabaseDirectory directory);

    /// open_read_only() on the database of `root`, reached inside it (D181).
    [[nodiscard]] static core::Expected<Database>
    open_read_only_in(const std::filesystem::path& root);

    [[nodiscard]] std::int64_t schema_version() const noexcept;

    /// Empties the -wal file while keeping it on disk (end of every transaction, D54).
    /// False when a reader kept it from being emptied.
    [[nodiscard]] core::Expected<bool> checkpoint();

private:
    // Only the db module reaches the SQLite connection.
    friend class PackageStore;
    friend class SqlTransaction;
    friend class TransactionLog;

    Database(DatabaseDirectory directory, SqliteConnection connection,
             std::int64_t schema_version) noexcept;

    /// Held open while SQLite reaches its files through it; declared first, so
    /// that it is closed after the connection.
    DatabaseDirectory directory_;
    SqliteConnection connection_;
    std::int64_t schema_version_;
};

} // namespace kpb::db
