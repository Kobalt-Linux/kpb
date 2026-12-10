// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string_view>

#include "core/expected.hpp"
#include "db/database_directory.hpp"
#include "db/sqlite_connection.hpp"

namespace kpb::db {

/// Name of the copy kept before migrating away from `version` (D54):
/// "kpb.db" becomes "kpb.db.bak-v<version>".
[[nodiscard]] std::filesystem::path backup_file_for(const std::filesystem::path& database_file,
                                                    std::int64_t version);

/// Brings the database up to the version given by `migrations` (docs/spec/banco-local.md).
///
/// - A database newer than the migrations know is refused.
/// - Before migrating an existing database, a copy is written next to it. The
///   copies of earlier migrations are deleted only after this one succeeds.
/// - All pending migrations run in a single SQL transaction.
///
/// The caller must hold the transaction lock. Returns the resulting version.
[[nodiscard]] core::Expected<std::int64_t>
migrate_schema(SqliteConnection& connection, const DatabaseFile& database_file,
               std::span<const std::string_view> migrations);

} // namespace kpb::db
