// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/schema_migration.hpp"

#include <string>
#include <system_error>

namespace kpb::db {

namespace {

/// The SQLite message that a db error carries as its last parameter.
std::string sqlite_detail(const core::Error& cause) {
    return cause.params().empty() ? std::string{} : cause.params().back();
}

std::unexpected<core::Error> migration_failed(const std::filesystem::path& file,
                                              const core::Error& cause) {
    return std::unexpected(core::Error(core::ErrorCode::DatabaseMigrationFailed,
                                       {file.string(), sqlite_detail(cause)}));
}

core::Expected<void> write_backup(SqliteConnection& connection, const DatabaseFile& backup_file) {
    std::error_code ignored;
    std::filesystem::remove(backup_file.access, ignored); // VACUUM INTO refuses an existing file

    if (auto copied = connection.copy_to(backup_file.access); !copied) {
        return std::unexpected(
            core::Error(core::ErrorCode::DatabaseBackupFailed,
                        {backup_file.shown.string(), sqlite_detail(copied.error())}));
    }
    return {};
}

/// Best-effort rollback: the error worth reporting is the one that caused it.
void roll_back(SqliteConnection& connection) {
    [[maybe_unused]] const auto rolled_back = connection.execute("ROLLBACK");
}

core::Expected<void> apply_migrations(SqliteConnection& connection,
                                      std::span<const std::string_view> pending,
                                      std::int64_t target_version) {
    if (auto begun = connection.execute("BEGIN IMMEDIATE"); !begun) {
        return begun;
    }
    for (const std::string_view migration : pending) {
        if (auto applied = connection.execute(migration); !applied) {
            roll_back(connection);
            return applied;
        }
    }
    const std::string set_version = "PRAGMA user_version = " + std::to_string(target_version);
    if (auto versioned = connection.execute(set_version); !versioned) {
        roll_back(connection);
        return versioned;
    }
    return connection.execute("COMMIT");
}

DatabaseFile backup_of(const DatabaseFile& database_file, std::int64_t version) {
    return {.access = backup_file_for(database_file.access, version),
            .shown = backup_file_for(database_file.shown, version)};
}

void delete_backups_older_than(const std::filesystem::path& database_file, std::int64_t version) {
    for (std::int64_t older = 1; older < version; ++older) {
        std::error_code ignored;
        std::filesystem::remove(backup_file_for(database_file, older), ignored);
    }
}

} // namespace

std::filesystem::path backup_file_for(const std::filesystem::path& database_file,
                                      std::int64_t version) {
    std::filesystem::path backup = database_file;
    backup += ".bak-v" + std::to_string(version);
    return backup;
}

core::Expected<std::int64_t> migrate_schema(SqliteConnection& connection,
                                            const DatabaseFile& database_file,
                                            std::span<const std::string_view> migrations) {
    const auto found = connection.query_integer("PRAGMA user_version");
    if (!found) {
        return std::unexpected(found.error());
    }
    const std::int64_t current_version = *found;
    const auto target_version = static_cast<std::int64_t>(migrations.size());

    if (current_version > target_version) {
        return std::unexpected(
            core::Error(core::ErrorCode::DatabaseTooNew,
                        {database_file.shown.string(), std::to_string(current_version),
                         std::to_string(target_version)}));
    }
    if (current_version == target_version) {
        return current_version;
    }

    // Version 0 is a database that was just created: there is nothing to keep.
    const bool has_data = current_version > 0;
    if (has_data) {
        if (auto backed_up = write_backup(connection, backup_of(database_file, current_version));
            !backed_up) {
            return std::unexpected(backed_up.error());
        }
    }

    const auto pending = migrations.subspan(static_cast<std::size_t>(current_version));
    if (auto migrated = apply_migrations(connection, pending, target_version); !migrated) {
        return migration_failed(database_file.shown, migrated.error());
    }

    if (has_data) {
        delete_backups_older_than(database_file.access, current_version);
    }
    return target_version;
}

} // namespace kpb::db
