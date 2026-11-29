// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/database.hpp"

#include <filesystem>
#include <string_view>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>
#include <unistd.h>

#include "db/database_directory.hpp"
#include "db/database_paths.hpp"
#include "db/schema.hpp"
#include "db/sqlite_connection.hpp"
#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::db::Database;
using kpb::db::OpenMode;
using kpb::db::SqliteConnection;
using kpb::db::TransactionLock;

namespace {

/// A root with the database directory in place and the lock held.
struct TestRoot {
    kpb::tests::TemporaryDirectory directory;
    std::filesystem::path file;
    TransactionLock lock;

    TestRoot()
        : file(kpb::db::database_file(directory.path())), lock(acquire_lock(directory.path())) {}

    static TransactionLock acquire_lock(const std::filesystem::path& root) {
        REQUIRE(kpb::db::prepare_database_directory(root));
        return TransactionLock::acquire(kpb::db::lock_file(root)).value();
    }
};

std::filesystem::perms permissions_of(const std::filesystem::path& path) {
    return std::filesystem::status(path).permissions();
}

constexpr auto mode_0644 = std::filesystem::perms::owner_read |
                           std::filesystem::perms::owner_write |
                           std::filesystem::perms::group_read | std::filesystem::perms::others_read;

std::filesystem::path companion(const std::filesystem::path& file, std::string_view suffix) {
    std::filesystem::path result = file;
    result += suffix;
    return result;
}

/// Restores the process umask when the test ends.
class UmaskGuard {
public:
    explicit UmaskGuard(mode_t mask) noexcept : previous_(::umask(mask)) {}
    ~UmaskGuard() { ::umask(previous_); }
    UmaskGuard(const UmaskGuard&) = delete;
    UmaskGuard& operator=(const UmaskGuard&) = delete;
    UmaskGuard(UmaskGuard&&) = delete;
    UmaskGuard& operator=(UmaskGuard&&) = delete;

private:
    mode_t previous_;
};

} // namespace

TEST_CASE("a new database gets the current schema", "[db]") {
    TestRoot root;
    auto database = Database::open_for_writing(root.file, root.lock);
    REQUIRE(database);
    CHECK(database->schema_version() == kpb::db::current_schema_version());

    auto connection = SqliteConnection::open(root.file, OpenMode::ReadOnly).value();
    CHECK(connection.query_integer("SELECT count(*) FROM sqlite_master WHERE type = 'table'") == 9);
    CHECK(connection.query_text("PRAGMA journal_mode") == "wal");
}

TEST_CASE("database files are readable by everyone whatever the umask", "[db]") {
    TestRoot root;
    {
        const UmaskGuard restrictive_umask(0077);
        REQUIRE(Database::open_for_writing(root.file, root.lock));
    }
    CHECK(permissions_of(root.file) == mode_0644);
    CHECK(permissions_of(companion(root.file, "-wal")) == mode_0644);
}

TEST_CASE("the -wal file survives closing the database", "[db]") {
    TestRoot root;
    REQUIRE(Database::open_for_writing(root.file, root.lock));
    // The database object is gone here; with SQLITE_FCNTL_PERSIST_WAL the file stays.
    CHECK(std::filesystem::exists(companion(root.file, "-wal")));
}

TEST_CASE("a checkpoint empties the -wal file but keeps it", "[db]") {
    TestRoot root;
    auto database = Database::open_for_writing(root.file, root.lock);
    REQUIRE(database);
    REQUIRE(database->checkpoint());

    const auto wal = companion(root.file, "-wal");
    CHECK(std::filesystem::exists(wal));
    CHECK(std::filesystem::file_size(wal) == 0);
}

TEST_CASE("reopening a current database creates no backup", "[db]") {
    TestRoot root;
    REQUIRE(Database::open_for_writing(root.file, root.lock));
    REQUIRE(Database::open_for_writing(root.file, root.lock));
    CHECK_FALSE(std::filesystem::exists(companion(root.file, ".bak-v1")));
}

TEST_CASE("a database written by a newer KPB is refused", "[db]") {
    TestRoot root;
    REQUIRE(Database::open_for_writing(root.file, root.lock));
    {
        auto connection = SqliteConnection::open(root.file, OpenMode::ReadWrite).value();
        REQUIRE(connection.execute("PRAGMA user_version = 99"));
    }

    const auto for_writing = Database::open_for_writing(root.file, root.lock);
    REQUIRE_FALSE(for_writing);
    CHECK(for_writing.error().code() == ErrorCode::DatabaseTooNew);

    const auto read_only = Database::open_read_only(root.file);
    REQUIRE_FALSE(read_only);
    CHECK(read_only.error().code() == ErrorCode::DatabaseTooNew);
}

TEST_CASE("read-only access to a missing database is reported", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto database = Database::open_read_only(directory.path() / "kpb.db");
    REQUIRE_FALSE(database);
    CHECK(database.error().code() == ErrorCode::DatabaseNotFound);
}

TEST_CASE("read-only access refuses a database that still needs migrating", "[db]") {
    TestRoot root;
    REQUIRE(Database::open_for_writing(root.file, root.lock));
    {
        auto connection = SqliteConnection::open(root.file, OpenMode::ReadWrite).value();
        REQUIRE(connection.execute("PRAGMA user_version = 0"));
    }

    const auto database = Database::open_read_only(root.file);
    REQUIRE_FALSE(database);
    CHECK(database.error().code() == ErrorCode::DatabaseOutdated);
}

// D12: a user without root reads the WAL database while having no write
// permission on the files or their directory. Root ignores permissions, so the
// situation can only be simulated when the tests run as a normal user.
TEST_CASE("the database can be read without write permission (D12)", "[db]") {
    if (::geteuid() == 0) {
        SKIP("running as root: permissions cannot be taken away");
    }

    TestRoot root;
    REQUIRE(Database::open_for_writing(root.file, root.lock));

    const auto read_only = std::filesystem::perms::owner_read | std::filesystem::perms::group_read |
                           std::filesystem::perms::others_read;
    const auto directory = root.file.parent_path();
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        std::filesystem::permissions(entry.path(), read_only);
    }
    std::filesystem::permissions(directory, read_only | std::filesystem::perms::owner_exec |
                                                std::filesystem::perms::group_exec |
                                                std::filesystem::perms::others_exec);

    const auto database = Database::open_read_only(root.file);
    REQUIRE(database);
    CHECK(database->schema_version() == kpb::db::current_schema_version());
}
