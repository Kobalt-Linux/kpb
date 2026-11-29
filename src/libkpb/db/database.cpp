// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/database.hpp"

#include <string>
#include <system_error>
#include <utility>

#include "db/schema.hpp"
#include "db/schema_migration.hpp"

namespace kpb::db {

namespace {

constexpr auto readable_by_everyone =
    std::filesystem::perms::owner_read | std::filesystem::perms::owner_write |
    std::filesystem::perms::group_read | std::filesystem::perms::others_read;

std::filesystem::path with_suffix(const std::filesystem::path& file, const char* suffix) {
    std::filesystem::path result = file;
    result += suffix;
    return result;
}

/// Sets mode 0644 on the database and its WAL companions, whatever the umask was.
void make_readable_by_everyone(const std::filesystem::path& file) {
    for (const auto& path : {file, with_suffix(file, "-wal"), with_suffix(file, "-shm")}) {
        std::error_code ignored; // the -shm file may legitimately be missing
        std::filesystem::permissions(path, readable_by_everyone,
                                     std::filesystem::perm_options::replace, ignored);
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

Database::Database(SqliteConnection connection, std::int64_t schema_version) noexcept
    : connection_(std::move(connection)), schema_version_(schema_version) {}

core::Expected<Database> Database::open_for_writing(const std::filesystem::path& file,
                                                    [[maybe_unused]] const TransactionLock& lock) {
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

    make_readable_by_everyone(file);
    return Database(std::move(*connection), *version);
}

core::Expected<Database> Database::open_read_only(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        return std::unexpected(core::Error(core::ErrorCode::DatabaseNotFound, {file.string()}));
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
        return std::unexpected(core::Error(
            core::ErrorCode::DatabaseTooNew,
            {file.string(), std::to_string(*version), std::to_string(current_schema_version())}));
    }
    if (*version < current_schema_version()) {
        return std::unexpected(core::Error(core::ErrorCode::DatabaseOutdated,
                                           {file.string(), std::to_string(*version)}));
    }

    return Database(std::move(*connection), *version);
}

std::int64_t Database::schema_version() const noexcept {
    return schema_version_;
}

core::Expected<void> Database::checkpoint() {
    return connection_.execute("PRAGMA wal_checkpoint(TRUNCATE)");
}

} // namespace kpb::db
