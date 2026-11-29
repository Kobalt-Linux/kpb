// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "core/expected.hpp"
#include "db/package_record.hpp"
#include "db/sqlite_connection.hpp"

namespace kpb::db {

// Reading and writing the rows of one package. Internal to the db module: other
// modules go through PackageStore.

/// A package row read from the database, with the id its child rows refer to.
struct StoredPackage {
    std::int64_t id = 0;
    PackageRecord record; ///< Child vectors are empty until read_children().
};

/// Inserts the packages row. Returns the new id.
[[nodiscard]] core::Expected<std::int64_t> insert_package_row(SqliteConnection& connection,
                                                              const PackageRecord& package);

/// Rewrites the packages row with the same name, keeping its id. Returns false if
/// no package has that name.
[[nodiscard]] core::Expected<bool> update_package_row(SqliteConnection& connection,
                                                      const PackageRecord& package);

[[nodiscard]] core::Expected<std::optional<StoredPackage>>
read_package_row(SqliteConnection& connection, std::string_view name);

[[nodiscard]] core::Expected<void> insert_children(SqliteConnection& connection,
                                                   std::int64_t package_id,
                                                   const PackageRecord& package);

[[nodiscard]] core::Expected<void> delete_children(SqliteConnection& connection,
                                                   std::int64_t package_id);

[[nodiscard]] core::Expected<void> read_children(SqliteConnection& connection,
                                                 std::int64_t package_id, PackageRecord& package);

} // namespace kpb::db
