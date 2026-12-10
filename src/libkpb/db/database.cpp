// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/database.hpp"

#include <string>
#include <system_error>
#include <utility>

#include <sys/stat.h>

#include "db/schema.hpp"
#include "db/schema_migration.hpp"

namespace kpb::db {

namespace {

constexpr mode_t readable_by_everyone = 0644;

/// Sets mode 0644 on the database and its WAL companions, whatever the umask was.
/// The directory belongs to us and nobody else writes in it (D181).
void make_readable_by_everyone(const DatabaseDirectory& directory) {
    for (const char* name : {"kpb.db", "kpb.db-wal", "kpb.db-shm"}) {
        // The -shm file may legitimately be missing.
        ::fchmodat(directory.descriptor().get(), name, readable_by_everyone, 0);
    }
}

core::Expected<void> configure_for_writing(SqliteConnection& connection) {
    const auto journal_mode = connection.query_text("PRAGMA journal_mode = WAL");
    if (!journal_mode) {
        return std::unexpected(journal_mode.error());
    }
    if (*journal_mode != "wal") {
        return std::unexpected(core::Error(core::ErrorCode::DatabaseQueryFailed, {*journal_mode}));
    }
    if (auto configured = connection.execute("PRAGMA synchronous = FULL; PRAGMA foreign_keys = ON");
        !configured) {
        return configured;
    }
    return connection.keep_wal_file();
}

} // namespace

Database::Database(DatabaseDirectory directory, SqliteConnection connection,
                   std::int64_t schema_version) noexcept
    : directory_(std::move(directory)), connection_(std::move(connection)),
      schema_version_(schema_version) {}

core::Expected<Database> Database::open_for_writing(DatabaseDirectory directory,
                                                    [[maybe_unused]] const TransactionLock& lock) {
    const DatabaseFile file = directory.file("kpb.db");
    auto connection = SqliteConnection::open(file, OpenMode::ReadWrite);
    if (!connection) {
        return std::unexpected(connection.error());
    }
    if (auto configured = configure_for_writing(*connection); !configured) {
        return std::unexpected(configured.error());
    }

    const auto version = migrate_schema(*connection, file, schema_migrations());
    if (!version) {
        return std::unexpected(version.error());
    }

    make_readable_by_everyone(directory);
    return Database(std::move(directory), std::move(*connection), *version);
}

core::Expected<Database> Database::open_read_only(DatabaseDirectory directory) {
    const DatabaseFile file = directory.file("kpb.db");
    struct stat status{};
    if (::fstatat(directory.descriptor().get(), "kpb.db", &status, 0) != 0) {
        return std::unexpected(
            core::Error(core::ErrorCode::DatabaseNotFound, {file.shown.string()}));
    }

    auto connection = SqliteConnection::open(file, OpenMode::ReadOnly);
    if (!connection) {
        return std::unexpected(connection.error());
    }

    const auto version = connection->query_integer("PRAGMA user_version");
    if (!version) {
        return std::unexpected(version.error());
    }
    if (*version > current_schema_version()) {
        return std::unexpected(core::Error(core::ErrorCode::DatabaseTooNew,
                                           {file.shown.string(), std::to_string(*version),
                                            std::to_string(current_schema_version())}));
    }
    if (*version < current_schema_version()) {
        return std::unexpected(core::Error(core::ErrorCode::DatabaseOutdated,
                                           {file.shown.string(), std::to_string(*version)}));
    }

    return Database(std::move(directory), std::move(*connection), *version);
}

core::Expected<Database> Database::open_read_only_in(const std::filesystem::path& root) {
    // A root that does not exist has no database either.
    std::error_code error;
    if (!std::filesystem::exists(root, error)) {
        return std::unexpected(core::Error(core::ErrorCode::DatabaseNotFound,
                                           {(root / "var/lib/kpb/kpb.db").string()}));
    }
    auto opened_root = fs::RootDirectory::open(root);
    if (!opened_root) {
        return std::unexpected(opened_root.error());
    }
    auto directory = DatabaseDirectory::open_existing(*opened_root);
    if (!directory) {
        return std::unexpected(directory.error());
    }
    return open_read_only(std::move(*directory));
}

std::int64_t Database::schema_version() const noexcept {
    return schema_version_;
}

core::Expected<bool> Database::checkpoint() {
    // The first column of the result is "busy": 1 if the WAL could not be emptied.
    auto busy = connection_.query_integer("PRAGMA wal_checkpoint(TRUNCATE)");
    if (!busy) {
        return std::unexpected(busy.error());
    }
    return *busy == 0;
}

} // namespace kpb::db
