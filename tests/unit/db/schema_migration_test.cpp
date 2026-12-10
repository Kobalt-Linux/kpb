// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/schema_migration.hpp"

#include <array>
#include <filesystem>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "db/sqlite_connection.hpp"
#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::db::backup_file_for;
using kpb::db::migrate_schema;
using kpb::db::OpenMode;
using kpb::db::SqliteConnection;

namespace {

// Small stand-in migrations: the real schema is covered by database_test.cpp.
constexpr std::array<std::string_view, 3> migrations = {
    "CREATE TABLE first (id INTEGER)",
    "CREATE TABLE second (id INTEGER)",
    "CREATE TABLE third (id INTEGER)",
};

std::span<const std::string_view> first(std::size_t count) {
    return std::span(migrations).first(count);
}

SqliteConnection open(const std::filesystem::path& file) {
    return SqliteConnection::open(file, OpenMode::ReadWrite).value();
}

} // namespace

TEST_CASE("a new database is migrated without a backup", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "kpb.db";
    auto connection = open(file);

    CHECK(migrate_schema(connection, {.access = file, .shown = file}, first(1)) == 1);
    CHECK(connection.query_integer("PRAGMA user_version") == 1);
    CHECK_FALSE(std::filesystem::exists(backup_file_for(file, 0)));
}

TEST_CASE("a current database is left untouched", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "kpb.db";
    auto connection = open(file);
    REQUIRE(migrate_schema(connection, {.access = file, .shown = file}, first(1)));

    CHECK(migrate_schema(connection, {.access = file, .shown = file}, first(1)) == 1);
    CHECK_FALSE(std::filesystem::exists(backup_file_for(file, 1)));
}

TEST_CASE("an existing database is backed up before migrating", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "kpb.db";
    auto connection = open(file);
    REQUIRE(migrate_schema(connection, {.access = file, .shown = file}, first(1)));

    CHECK(migrate_schema(connection, {.access = file, .shown = file}, first(2)) == 2);
    REQUIRE(std::filesystem::exists(backup_file_for(file, 1)));

    // The backup is the database as it was before this migration.
    auto backup = open(backup_file_for(file, 1));
    CHECK(backup.query_integer("PRAGMA user_version") == 1);
}

TEST_CASE("an older backup is deleted only after the next migration succeeds", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "kpb.db";
    auto connection = open(file);
    REQUIRE(migrate_schema(connection, {.access = file, .shown = file}, first(1)));
    REQUIRE(migrate_schema(connection, {.access = file, .shown = file}, first(2)));

    CHECK(migrate_schema(connection, {.access = file, .shown = file}, first(3)) == 3);
    CHECK_FALSE(std::filesystem::exists(backup_file_for(file, 1)));
    CHECK(std::filesystem::exists(backup_file_for(file, 2)));
}

TEST_CASE("a failed migration changes nothing", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "kpb.db";
    auto connection = open(file);
    REQUIRE(migrate_schema(connection, {.access = file, .shown = file}, first(1)));

    constexpr std::array<std::string_view, 3> broken = {
        migrations[0], "CREATE TABLE fourth (id INTEGER)", "THIS IS NOT SQL"};
    const auto result = migrate_schema(connection, {.access = file, .shown = file}, broken);
    REQUIRE_FALSE(result);
    CHECK(result.error().code() == ErrorCode::DatabaseMigrationFailed);

    // The whole migration was rolled back: no version change, no new table.
    CHECK(connection.query_integer("PRAGMA user_version") == 1);
    CHECK(connection.query_integer("SELECT count(*) FROM sqlite_master WHERE name = 'fourth'") ==
          0);
    // The backup of the previous version is kept.
    CHECK(std::filesystem::exists(backup_file_for(file, 1)));
}

TEST_CASE("a database newer than the known migrations is refused", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "kpb.db";
    auto connection = open(file);
    REQUIRE(migrate_schema(connection, {.access = file, .shown = file}, first(3)));

    const auto result = migrate_schema(connection, {.access = file, .shown = file}, first(1));
    REQUIRE_FALSE(result);
    CHECK(result.error().code() == ErrorCode::DatabaseTooNew);
}
