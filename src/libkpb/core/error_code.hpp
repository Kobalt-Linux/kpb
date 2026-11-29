// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::core {

/// Identifies what went wrong. Codes carry no text: the frontend translates them
/// into a message for the user (D58, D59).
enum class ErrorCode : std::uint8_t {
    // version module
    InvalidEpoch,
    InvalidPkgver,
    InvalidPkgrel,
    MissingPkgrel,
    InvalidConstraint,

    // db module
    DirectoryCreationFailed, ///< Params: directory, errno.
    LockBusy,                ///< Another transaction holds the lock. Params: lock file.
    LockFailed,              ///< The lock could not be taken. Params: lock file, errno.
    DatabaseNotFound,        ///< Read-only open of a missing database. Params: file.
    DatabaseOpenFailed,      ///< Params: file, SQLite message.
    DatabaseQueryFailed,     ///< Params: SQLite message.
    DatabaseTooNew,          ///< Params: file, schema version found, newest known version.
    DatabaseOutdated,        ///< Read-only open needs a migration. Params: file, version found.
    DatabaseBackupFailed,    ///< Params: backup file, SQLite message.
    DatabaseMigrationFailed, ///< Params: file, SQLite message.
    DatabaseInvalidValue, ///< A stored value is not one the schema allows. Params: column, value.
    PackageNotFound,      ///< Params: package name.
    TransactionNotFound,  ///< Params: transaction id.
};

} // namespace kpb::core
