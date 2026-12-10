// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/package_store.hpp"

#include <string>
#include <utility>

#include "db/column_codes.hpp"
#include "db/package_record_io.hpp"
#include "db/sqlite_statement.hpp"

namespace kpb::db {

namespace {

std::unexpected<core::Error> package_not_found(std::string_view name) {
    return std::unexpected(core::Error(core::ErrorCode::PackageNotFound, {std::string(name)}));
}

std::unexpected<core::Error> invalid_value(std::string_view column, std::string value) {
    return std::unexpected(core::Error(core::ErrorCode::DatabaseInvalidValue,
                                       {std::string(column), std::move(value)}));
}

/// "[epoch:]pkgver-pkgrel", the text form used by constraints (docs/spec/versoes.md).
std::string full_version_text(std::int64_t epoch, const std::string& pkgver, std::int64_t pkgrel) {
    std::string text;
    if (epoch != 0) {
        text = std::to_string(epoch) + ':';
    }
    return text + pkgver + '-' + std::to_string(pkgrel);
}

/// Runs a query, binding `parameter` as ?1 when given, and turns each row into a T.
template <typename T, typename RowReader>
core::Expected<std::vector<T>> collect(SqliteConnection& connection, std::string_view sql,
                                       std::optional<std::string_view> parameter,
                                       RowReader read_row) {
    auto statement = SqliteStatement::prepare(connection, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    if (parameter) {
        statement->bind_text(1, *parameter);
    }

    std::vector<T> rows;
    while (true) {
        const auto has_row = statement->step();
        if (!has_row) {
            return std::unexpected(has_row.error());
        }
        if (!*has_row) {
            return rows;
        }
        auto row = read_row(*statement);
        if (!row) {
            return std::unexpected(row.error());
        }
        rows.push_back(std::move(*row));
    }
}

} // namespace

PackageStore::PackageStore(Database& database) noexcept : connection_(database.connection_) {}

core::Expected<void> PackageStore::insert(const PackageRecord& package) {
    const auto id = insert_package_row(connection_, package);
    if (!id) {
        return std::unexpected(id.error());
    }
    return insert_children(connection_, *id, package);
}

core::Expected<void> PackageStore::replace(const PackageRecord& package) {
    const auto id = require_id(package.name);
    if (!id) {
        return std::unexpected(id.error());
    }
    if (auto updated = update_package_row(connection_, package); !updated) {
        return std::unexpected(updated.error());
    }
    if (auto deleted = delete_children(connection_, *id); !deleted) {
        return deleted;
    }
    return insert_children(connection_, *id, package);
}

core::Expected<void> PackageStore::remove(std::string_view name) {
    auto statement = SqliteStatement::prepare(connection_, "DELETE FROM packages WHERE name = ?1");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_text(1, name);
    if (auto deleted = statement->run(); !deleted) {
        return deleted;
    }
    // The child rows go with it: ON DELETE CASCADE, with foreign_keys = ON.
    if (connection_.changed_rows() == 0) {
        return package_not_found(name);
    }
    return {};
}

core::Expected<void> PackageStore::set_reason(std::string_view name, InstallReason reason) {
    auto statement =
        SqliteStatement::prepare(connection_, "UPDATE packages SET reason = ?2 WHERE name = ?1");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_text(1, name);
    statement->bind_text(2, to_column_text(reason));
    if (auto updated = statement->run(); !updated) {
        return updated;
    }
    if (connection_.changed_rows() == 0) {
        return package_not_found(name);
    }
    return {};
}

core::Expected<std::optional<PackageRecord>> PackageStore::find(std::string_view name) {
    auto stored = read_package_row(connection_, name);
    if (!stored) {
        return std::unexpected(stored.error());
    }
    if (!*stored) {
        return std::nullopt;
    }
    if (auto read = read_children(connection_, (*stored)->id, (*stored)->record); !read) {
        return std::unexpected(read.error());
    }
    return std::move((*stored)->record);
}

core::Expected<std::vector<PackageSummary>> PackageStore::list(std::optional<InstallReason> only) {
    const std::string_view sql =
        only ? "SELECT name, epoch, pkgver, pkgrel, description, reason, arch FROM packages"
               " WHERE reason = ?1 ORDER BY name"
             : "SELECT name, epoch, pkgver, pkgrel, description, reason, arch FROM packages"
               " ORDER BY name";
    const std::optional<std::string_view> reason_text =
        only ? std::optional(to_column_text(*only)) : std::nullopt;

    return collect<PackageSummary>(
        connection_, sql, reason_text,
        [](const SqliteStatement& row) -> core::Expected<PackageSummary> {
            const std::string text = row.column_text(5);
            const auto reason = install_reason_from_column(text);
            if (!reason) {
                return invalid_value("packages.reason", text);
            }
            return PackageSummary{.name = row.column_text(0),
                                  .epoch = row.column_integer(1),
                                  .pkgver = row.column_text(2),
                                  .pkgrel = row.column_integer(3),
                                  .description = row.column_text(4),
                                  .reason = *reason,
                                  .arch = row.column_text(6)};
        });
}

core::Expected<std::vector<std::string>> PackageStore::owners_of(std::string_view path) {
    return collect<std::string>(
        connection_,
        "SELECT p.name FROM files f JOIN packages p ON p.id = f.package_id WHERE f.path = ?1"
        " UNION"
        " SELECT p.name FROM dirs d JOIN packages p ON p.id = d.package_id WHERE d.path = ?1"
        " ORDER BY 1",
        path, [](const SqliteStatement& row) -> core::Expected<std::string> {
            return row.column_text(0);
        });
}

core::Expected<std::vector<Provider>> PackageStore::find_providers(std::string_view name) {
    auto by_name = collect<Provider>(
        connection_, "SELECT name, epoch, pkgver, pkgrel FROM packages WHERE name = ?1", name,
        [](const SqliteStatement& row) -> core::Expected<Provider> {
            return Provider{.package_name = row.column_text(0),
                            .is_the_package_itself = true,
                            .version = full_version_text(row.column_integer(1), row.column_text(2),
                                                         row.column_integer(3))};
        });
    if (!by_name) {
        return by_name;
    }

    auto by_provides = collect<Provider>(
        connection_,
        "SELECT p.name, r.version FROM relations r JOIN packages p ON p.id = r.package_id"
        " WHERE r.kind = 'provides' AND r.name = ?1 ORDER BY p.name",
        name, [](const SqliteStatement& row) -> core::Expected<Provider> {
            return Provider{.package_name = row.column_text(0),
                            .is_the_package_itself = false,
                            .version = row.column_optional_text(1)};
        });
    if (!by_provides) {
        return by_provides;
    }

    by_name->insert(by_name->end(), by_provides->begin(), by_provides->end());
    return by_name;
}

core::Expected<std::vector<Dependent>> PackageStore::find_dependents(std::string_view name) {
    return find_relations_naming(RelationKind::Depends, name);
}

core::Expected<std::vector<Dependent>> PackageStore::find_conflicting(std::string_view name) {
    return find_relations_naming(RelationKind::Conflicts, name);
}

core::Expected<std::vector<Dependent>> PackageStore::find_relations_naming(RelationKind kind,
                                                                           std::string_view name) {
    auto statement = SqliteStatement::prepare(
        connection_, "SELECT p.name, r.name, r.op, r.version FROM relations r"
                     " JOIN packages p ON p.id = r.package_id"
                     " WHERE r.kind = ?1 AND r.name = ?2 ORDER BY p.name");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_text(1, to_column_text(kind));
    statement->bind_text(2, name);
    std::vector<Dependent> found;
    while (true) {
        const auto has_row = statement->step();
        if (!has_row) {
            return std::unexpected(has_row.error());
        }
        if (!*has_row) {
            return found;
        }
        found.push_back(Dependent{.package_name = statement->column_text(0),
                                  .dependency = {.kind = kind,
                                                 .name = statement->column_text(1),
                                                 .op = statement->column_optional_text(2),
                                                 .version = statement->column_optional_text(3),
                                                 .note = std::nullopt}});
    }
}

core::Expected<std::vector<std::string>> PackageStore::find_orphans() {
    return collect<std::string>(
        connection_,
        "SELECT p.name FROM packages p WHERE p.reason = 'dependency' AND NOT EXISTS ("
        "  SELECT 1 FROM relations r WHERE r.kind = 'depends' AND r.package_id <> p.id AND ("
        "    r.name = p.name OR r.name IN ("
        "      SELECT provided.name FROM relations provided"
        "      WHERE provided.package_id = p.id AND provided.kind = 'provides')))"
        " ORDER BY p.name",
        std::nullopt, [](const SqliteStatement& row) -> core::Expected<std::string> {
            return row.column_text(0);
        });
}

core::Expected<std::int64_t> PackageStore::require_id(std::string_view name) {
    auto statement =
        SqliteStatement::prepare(connection_, "SELECT id FROM packages WHERE name = ?1");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_text(1, name);
    const auto has_row = statement->step();
    if (!has_row) {
        return std::unexpected(has_row.error());
    }
    if (!*has_row) {
        return package_not_found(name);
    }
    return statement->column_integer(0);
}

} // namespace kpb::db
