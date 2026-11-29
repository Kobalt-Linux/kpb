// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/package_record_io.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <vector>

#include "db/column_codes.hpp"
#include "db/sqlite_statement.hpp"

namespace kpb::db {

namespace {

// Columns 1 to 14 of the packages table, in the order both statements bind them.
constexpr std::string_view insert_package_sql =
    "INSERT INTO packages (name, epoch, pkgver, pkgrel, description, url, arch, installed_size,"
    " build_date, install_date, packager, reason, origin, install_script)"
    " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14)";

constexpr std::string_view update_package_sql =
    "UPDATE packages SET epoch = ?2, pkgver = ?3, pkgrel = ?4, description = ?5, url = ?6,"
    " arch = ?7, installed_size = ?8, build_date = ?9, install_date = ?10, packager = ?11,"
    " reason = ?12, origin = ?13, install_script = ?14 WHERE name = ?1";

constexpr std::string_view select_package_sql =
    "SELECT id, name, epoch, pkgver, pkgrel, description, url, arch, installed_size,"
    " build_date, install_date, packager, reason, origin, install_script"
    " FROM packages WHERE name = ?1";

constexpr std::array<std::string_view, 5> child_tables = {"licenses", "relations", "files", "dirs",
                                                          "backups"};

std::unexpected<core::Error> invalid_value(std::string_view column, std::string value) {
    return std::unexpected(core::Error(core::ErrorCode::DatabaseInvalidValue,
                                       {std::string(column), std::move(value)}));
}

std::span<const std::uint8_t> bytes_of(std::string_view text) noexcept {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

void bind_package_columns(SqliteStatement& statement, const PackageRecord& package) {
    statement.bind_text(1, package.name);
    statement.bind_integer(2, package.epoch);
    statement.bind_text(3, package.pkgver);
    statement.bind_integer(4, package.pkgrel);
    statement.bind_text(5, package.description);
    statement.bind_optional_text(6, package.url);
    statement.bind_text(7, package.arch);
    statement.bind_integer(8, package.installed_size);
    statement.bind_integer(9, package.build_date);
    statement.bind_integer(10, package.install_date);
    statement.bind_optional_text(11, package.packager);
    statement.bind_text(12, to_column_text(package.reason));
    statement.bind_text(13, package.origin);
    if (package.install_script) {
        statement.bind_blob(14, bytes_of(*package.install_script));
    } else {
        statement.bind_null(14);
    }
}

core::Expected<core::Sha256Digest> digest_from_blob(std::string_view column,
                                                    const std::vector<std::uint8_t>& blob) {
    core::Sha256Digest digest{};
    if (blob.size() != digest.size()) {
        return invalid_value(column, std::to_string(blob.size()));
    }
    std::ranges::copy(blob, digest.begin());
    return digest;
}

/// Runs `sql` once for each element, binding it with `bind`.
template <typename Element, typename Binder>
core::Expected<void> insert_each(SqliteConnection& connection, std::string_view sql,
                                 const std::vector<Element>& elements, Binder bind) {
    if (elements.empty()) {
        return {};
    }
    auto statement = SqliteStatement::prepare(connection, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    for (const Element& element : elements) {
        bind(*statement, element);
        if (auto inserted = statement->run(); !inserted) {
            return inserted;
        }
        statement->reset();
    }
    return {};
}

/// Runs `sql` with the package id bound and calls `read_row` for each row.
template <typename RowReader>
core::Expected<void> for_each_row(SqliteConnection& connection, std::string_view sql,
                                  std::int64_t package_id, RowReader read_row) {
    auto statement = SqliteStatement::prepare(connection, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_integer(1, package_id);
    while (true) {
        const auto has_row = statement->step();
        if (!has_row) {
            return std::unexpected(has_row.error());
        }
        if (!*has_row) {
            return {};
        }
        if (auto read = read_row(*statement); !read) {
            return read;
        }
    }
}

core::Expected<void> insert_licenses(SqliteConnection& connection, std::int64_t package_id,
                                     const std::vector<std::string>& licenses) {
    return insert_each(connection, "INSERT INTO licenses (package_id, license) VALUES (?1, ?2)",
                       licenses,
                       [package_id](SqliteStatement& statement, const std::string& license) {
                           statement.bind_integer(1, package_id);
                           statement.bind_text(2, license);
                       });
}

core::Expected<void> insert_relations(SqliteConnection& connection, std::int64_t package_id,
                                      const std::vector<RelationRecord>& relations) {
    return insert_each(connection,
                       "INSERT INTO relations (package_id, kind, name, op, version, note)"
                       " VALUES (?1, ?2, ?3, ?4, ?5, ?6)",
                       relations,
                       [package_id](SqliteStatement& statement, const RelationRecord& relation) {
                           statement.bind_integer(1, package_id);
                           statement.bind_text(2, to_column_text(relation.kind));
                           statement.bind_text(3, relation.name);
                           statement.bind_optional_text(4, relation.op);
                           statement.bind_optional_text(5, relation.version);
                           statement.bind_optional_text(6, relation.note);
                       });
}

core::Expected<void> insert_files(SqliteConnection& connection, std::int64_t package_id,
                                  const std::vector<FileRecord>& files) {
    return insert_each(
        connection,
        "INSERT INTO files (package_id, path, type, mode, owner_name, group_name, uid, gid, caps,"
        " size, sha256, link_target) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)",
        files, [package_id](SqliteStatement& statement, const FileRecord& file) {
            statement.bind_integer(1, package_id);
            statement.bind_text(2, file.path);
            statement.bind_text(3, to_column_text(file.type));
            statement.bind_integer(4, file.mode);
            statement.bind_text(5, file.owner_name);
            statement.bind_text(6, file.group_name);
            statement.bind_integer(7, file.uid);
            statement.bind_integer(8, file.gid);
            statement.bind_optional_text(9, file.caps);
            statement.bind_integer(10, static_cast<std::int64_t>(file.size));
            if (file.sha256) {
                statement.bind_blob(11, *file.sha256);
            } else {
                statement.bind_null(11);
            }
            statement.bind_optional_text(12, file.link_target);
        });
}

core::Expected<void> insert_directories(SqliteConnection& connection, std::int64_t package_id,
                                        const std::vector<DirectoryRecord>& directories) {
    return insert_each(connection,
                       "INSERT INTO dirs (package_id, path, mode, owner_name, group_name, uid, gid)"
                       " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)",
                       directories,
                       [package_id](SqliteStatement& statement, const DirectoryRecord& directory) {
                           statement.bind_integer(1, package_id);
                           statement.bind_text(2, directory.path);
                           statement.bind_integer(3, directory.mode);
                           statement.bind_text(4, directory.owner_name);
                           statement.bind_text(5, directory.group_name);
                           statement.bind_integer(6, directory.uid);
                           statement.bind_integer(7, directory.gid);
                       });
}

core::Expected<void> insert_backups(SqliteConnection& connection, std::int64_t package_id,
                                    const std::vector<BackupRecord>& backups) {
    return insert_each(
        connection, "INSERT INTO backups (package_id, path, sha256) VALUES (?1, ?2, ?3)", backups,
        [package_id](SqliteStatement& statement, const BackupRecord& backup) {
            statement.bind_integer(1, package_id);
            statement.bind_text(2, backup.path);
            statement.bind_blob(3, backup.sha256);
        });
}

core::Expected<void> read_licenses(SqliteConnection& connection, std::int64_t package_id,
                                   std::vector<std::string>& licenses) {
    return for_each_row(
        connection, "SELECT license FROM licenses WHERE package_id = ?1 ORDER BY license",
        package_id, [&licenses](const SqliteStatement& row) -> core::Expected<void> {
            licenses.push_back(row.column_text(0));
            return {};
        });
}

core::Expected<void> read_relations(SqliteConnection& connection, std::int64_t package_id,
                                    std::vector<RelationRecord>& relations) {
    return for_each_row(
        connection,
        "SELECT kind, name, op, version, note FROM relations WHERE package_id = ?1 ORDER BY rowid",
        package_id, [&relations](const SqliteStatement& row) -> core::Expected<void> {
            const std::string kind_text = row.column_text(0);
            const auto kind = relation_kind_from_column(kind_text);
            if (!kind) {
                return invalid_value("relations.kind", kind_text);
            }
            relations.push_back({.kind = *kind,
                                 .name = row.column_text(1),
                                 .op = row.column_optional_text(2),
                                 .version = row.column_optional_text(3),
                                 .note = row.column_optional_text(4)});
            return {};
        });
}

core::Expected<void> read_files(SqliteConnection& connection, std::int64_t package_id,
                                std::vector<FileRecord>& files) {
    return for_each_row(
        connection,
        "SELECT path, type, mode, owner_name, group_name, uid, gid, caps, size, sha256, link_target"
        " FROM files WHERE package_id = ?1 ORDER BY path",
        package_id, [&files](const SqliteStatement& row) -> core::Expected<void> {
            const std::string type_text = row.column_text(1);
            const auto type = file_type_from_column(type_text);
            if (!type) {
                return invalid_value("files.type", type_text);
            }
            std::optional<core::Sha256Digest> sha256;
            if (!row.column_is_null(9)) {
                auto digest = digest_from_blob("files.sha256", row.column_blob(9));
                if (!digest) {
                    return std::unexpected(digest.error());
                }
                sha256 = *digest;
            }
            files.push_back({.path = row.column_text(0),
                             .type = *type,
                             .mode = static_cast<std::uint32_t>(row.column_integer(2)),
                             .owner_name = row.column_text(3),
                             .group_name = row.column_text(4),
                             .uid = static_cast<std::uint32_t>(row.column_integer(5)),
                             .gid = static_cast<std::uint32_t>(row.column_integer(6)),
                             .caps = row.column_optional_text(7),
                             .size = static_cast<std::uint64_t>(row.column_integer(8)),
                             .sha256 = sha256,
                             .link_target = row.column_optional_text(10)});
            return {};
        });
}

core::Expected<void> read_directories(SqliteConnection& connection, std::int64_t package_id,
                                      std::vector<DirectoryRecord>& directories) {
    return for_each_row(
        connection,
        "SELECT path, mode, owner_name, group_name, uid, gid FROM dirs"
        " WHERE package_id = ?1 ORDER BY path",
        package_id, [&directories](const SqliteStatement& row) -> core::Expected<void> {
            directories.push_back({.path = row.column_text(0),
                                   .mode = static_cast<std::uint32_t>(row.column_integer(1)),
                                   .owner_name = row.column_text(2),
                                   .group_name = row.column_text(3),
                                   .uid = static_cast<std::uint32_t>(row.column_integer(4)),
                                   .gid = static_cast<std::uint32_t>(row.column_integer(5))});
            return {};
        });
}

core::Expected<void> read_backups(SqliteConnection& connection, std::int64_t package_id,
                                  std::vector<BackupRecord>& backups) {
    return for_each_row(connection,
                        "SELECT path, sha256 FROM backups WHERE package_id = ?1 ORDER BY path",
                        package_id, [&backups](const SqliteStatement& row) -> core::Expected<void> {
                            auto digest = digest_from_blob("backups.sha256", row.column_blob(1));
                            if (!digest) {
                                return std::unexpected(digest.error());
                            }
                            backups.push_back({.path = row.column_text(0), .sha256 = *digest});
                            return {};
                        });
}

} // namespace

core::Expected<std::int64_t> insert_package_row(SqliteConnection& connection,
                                                const PackageRecord& package) {
    auto statement = SqliteStatement::prepare(connection, insert_package_sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    bind_package_columns(*statement, package);
    if (auto inserted = statement->run(); !inserted) {
        return std::unexpected(inserted.error());
    }
    return connection.last_insert_id();
}

core::Expected<bool> update_package_row(SqliteConnection& connection,
                                        const PackageRecord& package) {
    auto statement = SqliteStatement::prepare(connection, update_package_sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    bind_package_columns(*statement, package);
    if (auto updated = statement->run(); !updated) {
        return std::unexpected(updated.error());
    }
    return connection.changed_rows() > 0;
}

core::Expected<std::optional<StoredPackage>> read_package_row(SqliteConnection& connection,
                                                              std::string_view name) {
    auto statement = SqliteStatement::prepare(connection, select_package_sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_text(1, name);
    const auto has_row = statement->step();
    if (!has_row) {
        return std::unexpected(has_row.error());
    }
    if (!*has_row) {
        return std::nullopt;
    }

    const std::string reason_text = statement->column_text(12);
    const auto reason = install_reason_from_column(reason_text);
    if (!reason) {
        return invalid_value("packages.reason", reason_text);
    }

    std::optional<std::string> install_script;
    if (!statement->column_is_null(14)) {
        const auto bytes = statement->column_blob(14);
        install_script = std::string(bytes.begin(), bytes.end());
    }

    StoredPackage stored{.id = statement->column_integer(0), .record = {}};
    PackageRecord& record = stored.record;
    record.name = statement->column_text(1);
    record.epoch = statement->column_integer(2);
    record.pkgver = statement->column_text(3);
    record.pkgrel = statement->column_integer(4);
    record.description = statement->column_text(5);
    record.url = statement->column_optional_text(6);
    record.arch = statement->column_text(7);
    record.installed_size = statement->column_integer(8);
    record.build_date = statement->column_integer(9);
    record.install_date = statement->column_integer(10);
    record.packager = statement->column_optional_text(11);
    record.reason = *reason;
    record.origin = statement->column_text(13);
    record.install_script = std::move(install_script);
    return stored;
}

core::Expected<void> insert_children(SqliteConnection& connection, std::int64_t package_id,
                                     const PackageRecord& package) {
    if (auto done = insert_licenses(connection, package_id, package.licenses); !done) {
        return done;
    }
    if (auto done = insert_relations(connection, package_id, package.relations); !done) {
        return done;
    }
    if (auto done = insert_files(connection, package_id, package.files); !done) {
        return done;
    }
    if (auto done = insert_directories(connection, package_id, package.directories); !done) {
        return done;
    }
    return insert_backups(connection, package_id, package.backups);
}

core::Expected<void> delete_children(SqliteConnection& connection, std::int64_t package_id) {
    for (const std::string_view table : child_tables) {
        const std::string sql = "DELETE FROM " + std::string(table) + " WHERE package_id = ?1";
        auto statement = SqliteStatement::prepare(connection, sql);
        if (!statement) {
            return std::unexpected(statement.error());
        }
        statement->bind_integer(1, package_id);
        if (auto deleted = statement->run(); !deleted) {
            return deleted;
        }
    }
    return {};
}

core::Expected<void> read_children(SqliteConnection& connection, std::int64_t package_id,
                                   PackageRecord& package) {
    if (auto done = read_licenses(connection, package_id, package.licenses); !done) {
        return done;
    }
    if (auto done = read_relations(connection, package_id, package.relations); !done) {
        return done;
    }
    if (auto done = read_files(connection, package_id, package.files); !done) {
        return done;
    }
    if (auto done = read_directories(connection, package_id, package.directories); !done) {
        return done;
    }
    return read_backups(connection, package_id, package.backups);
}

} // namespace kpb::db
