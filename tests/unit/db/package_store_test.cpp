// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/package_store.hpp"

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "db/database.hpp"
#include "db/sql_transaction.hpp"
#include "test_database.hpp"

using kpb::core::ErrorCode;
using kpb::db::Database;
using kpb::db::FileType;
using kpb::db::InstallReason;
using kpb::db::PackageRecord;
using kpb::db::PackageStore;
using kpb::db::RelationKind;
using kpb::db::SqlTransaction;

namespace {

kpb::core::Sha256Digest digest_filled_with(std::uint8_t byte) {
    kpb::core::Sha256Digest digest{};
    digest.fill(byte);
    return digest;
}

// Builders for the child rows. They start from a default record and set only
// what each test needs, so every field keeps its declared default.

kpb::db::RelationRecord relation(RelationKind kind, std::string name,
                                 std::optional<std::string> op = std::nullopt,
                                 std::optional<std::string> version = std::nullopt) {
    kpb::db::RelationRecord record;
    record.kind = kind;
    record.name = std::move(name);
    record.op = std::move(op);
    record.version = std::move(version);
    return record;
}

kpb::db::DirectoryRecord root_directory(std::string path) {
    kpb::db::DirectoryRecord record;
    record.path = std::move(path);
    record.mode = 0755;
    record.owner_name = "root";
    record.group_name = "root";
    return record;
}

/// What distinguishes one test file from another.
struct FileContent {
    std::uint32_t mode;
    std::uint64_t size;
    std::uint8_t digest_byte;
};

kpb::db::FileRecord root_file(std::string path, FileContent content) {
    kpb::db::FileRecord record;
    record.path = std::move(path);
    record.type = FileType::File;
    record.mode = content.mode;
    record.owner_name = "root";
    record.group_name = "root";
    record.size = content.size;
    record.sha256 = digest_filled_with(content.digest_byte);
    return record;
}

kpb::db::FileRecord root_symlink(std::string path, std::string target) {
    kpb::db::FileRecord record;
    record.path = std::move(path);
    record.type = FileType::Symlink;
    record.mode = 0777;
    record.owner_name = "root";
    record.group_name = "root";
    record.link_target = std::move(target);
    return record;
}

PackageRecord zlib() {
    PackageRecord package;
    package.name = "zlib";
    package.pkgver = "1.3.1";
    package.pkgrel = 1;
    package.description = "Compression library";
    package.url = "https://zlib.net";
    package.arch = "x86_64";
    package.installed_size = 412672;
    package.build_date = 1764280800;
    package.install_date = 1764281000;
    package.reason = InstallReason::Dependency;
    package.origin = "local";
    package.licenses = {"Zlib"};
    package.relations = {
        relation(RelationKind::Depends, "glibc", ">=", "2.40"),
        relation(RelationKind::Provides, "so:libz.so.1"),
    };
    package.directories = {root_directory("usr"), root_directory("usr/lib")};
    package.files = {
        root_symlink("usr/lib/libz.so.1", "libz.so.1.3.1"),
        root_file("usr/lib/libz.so.1.3.1", {.mode = 0644, .size = 108632, .digest_byte = 0xAB}),
    };
    return package;
}

PackageRecord curl() {
    PackageRecord package;
    package.name = "curl";
    package.pkgver = "8.11.0";
    package.pkgrel = 2;
    package.description = "URL transfer tool";
    package.arch = "x86_64";
    package.origin = "local";
    package.relations = {relation(RelationKind::Depends, "so:libz.so.1")};
    package.directories = {root_directory("usr")};
    package.files = {
        root_file("usr/bin/curl", {.mode = 0755, .size = 300000, .digest_byte = 0x01})};
    return package;
}

void install(Database& database, const PackageRecord& package) {
    auto transaction = SqlTransaction::begin(database).value();
    REQUIRE(PackageStore(database).insert(package));
    REQUIRE(transaction.commit());
}

/// The installed package, or a failed test if it is not installed.
PackageRecord installed(Database& database, std::string_view name) {
    auto found = PackageStore(database).find(name).value();
    if (!found) {
        throw std::runtime_error("not installed: " + std::string(name));
    }
    return *found;
}

} // namespace

TEST_CASE("a package is stored and read back with all its rows", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());

    const PackageRecord package = installed(test.database(), "zlib");
    const PackageRecord expected = zlib();

    CHECK(package.pkgver == "1.3.1");
    CHECK(package.url == expected.url);
    CHECK(package.packager == std::nullopt);
    CHECK(package.reason == InstallReason::Dependency);
    CHECK(package.licenses == expected.licenses);
    REQUIRE(package.relations.size() == 2);
    CHECK(package.relations[0].op == ">=");
    CHECK(package.relations[1].name == "so:libz.so.1");
    REQUIRE(package.files.size() == 2);
    CHECK(package.files[0].link_target == "libz.so.1.3.1");
    CHECK_FALSE(package.files[0].sha256);
    CHECK(package.files[1].sha256 == expected.files[1].sha256);
    CHECK(package.directories.size() == 2);
}

TEST_CASE("a package that is not installed is not found", "[db]") {
    kpb::tests::TestDatabase test;
    const auto found = PackageStore(test.database()).find("zlib");
    REQUIRE(found);
    CHECK_FALSE(*found);
}

TEST_CASE("replacing a package keeps its id and rewrites its rows", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());
    const auto id_before = test.query("SELECT id FROM packages WHERE name = 'zlib'");

    PackageRecord upgraded = zlib();
    upgraded.pkgver = "1.3.2";
    upgraded.files.pop_back();
    {
        auto transaction = SqlTransaction::begin(test.database()).value();
        REQUIRE(PackageStore(test.database()).replace(upgraded));
        REQUIRE(transaction.commit());
    }

    CHECK(test.query("SELECT id FROM packages WHERE name = 'zlib'") == id_before);
    const PackageRecord upgraded_package = installed(test.database(), "zlib");
    CHECK(upgraded_package.pkgver == "1.3.2");
    CHECK(upgraded_package.files.size() == 1);
}

TEST_CASE("replacing a package that is not installed is reported", "[db]") {
    kpb::tests::TestDatabase test;
    const auto replaced = PackageStore(test.database()).replace(zlib());
    REQUIRE_FALSE(replaced);
    CHECK(replaced.error().code() == ErrorCode::PackageNotFound);
}

TEST_CASE("removing a package removes its rows", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());
    REQUIRE(PackageStore(test.database()).remove("zlib"));

    CHECK(test.query("SELECT count(*) FROM files") == 0);
    CHECK(test.query("SELECT count(*) FROM relations") == 0);
    CHECK(test.query("SELECT count(*) FROM dirs") == 0);

    const auto again = PackageStore(test.database()).remove("zlib");
    REQUIRE_FALSE(again);
    CHECK(again.error().code() == ErrorCode::PackageNotFound);
}

TEST_CASE("a file path can have only one owner", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());

    PackageRecord intruder = curl();
    intruder.files.push_back(zlib().files[1]);
    const auto inserted = PackageStore(test.database()).insert(intruder);
    REQUIRE_FALSE(inserted);
    CHECK(inserted.error().code() == ErrorCode::DatabaseQueryFailed);
}

TEST_CASE("an uncommitted SQL transaction leaves nothing behind", "[db]") {
    kpb::tests::TestDatabase test;
    {
        auto transaction = SqlTransaction::begin(test.database()).value();
        REQUIRE(PackageStore(test.database()).insert(zlib()));
    }
    CHECK(test.query("SELECT count(*) FROM packages") == 0);
}

TEST_CASE("the install reason can be changed", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());
    PackageStore store(test.database());

    REQUIRE(store.set_reason("zlib", InstallReason::Explicit));
    CHECK(installed(test.database(), "zlib").reason == InstallReason::Explicit);
    CHECK(store.set_reason("missing", InstallReason::Explicit).error().code() ==
          ErrorCode::PackageNotFound);
}

TEST_CASE("packages are listed by name and filtered by reason", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());
    install(test.database(), curl());
    PackageStore store(test.database());

    const auto all = store.list().value();
    REQUIRE(all.size() == 2);
    CHECK(all[0].name == "curl");
    CHECK(all[1].name == "zlib");

    const auto dependencies = store.list(InstallReason::Dependency).value();
    REQUIRE(dependencies.size() == 1);
    CHECK(dependencies[0].name == "zlib");
}

TEST_CASE("owners are found for files and shared directories", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());
    install(test.database(), curl());
    PackageStore store(test.database());

    CHECK(store.owners_of("usr/lib/libz.so.1.3.1").value() == std::vector<std::string>{"zlib"});
    CHECK(store.owners_of("usr").value() == std::vector<std::string>{"curl", "zlib"});
    CHECK(store.owners_of("etc/missing").value().empty());
}

TEST_CASE("providers include the package itself and what others provide", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());
    PackageStore store(test.database());

    const auto by_name = store.find_providers("zlib").value();
    REQUIRE(by_name.size() == 1);
    CHECK(by_name[0].is_the_package_itself);
    CHECK(by_name[0].version == "1.3.1-1");

    const auto by_provides = store.find_providers("so:libz.so.1").value();
    REQUIRE(by_provides.size() == 1);
    CHECK(by_provides[0].package_name == "zlib");
    CHECK_FALSE(by_provides[0].is_the_package_itself);
    CHECK_FALSE(by_provides[0].version);
}

TEST_CASE("the full version shows the epoch only when it is set", "[db]") {
    kpb::tests::TestDatabase test;
    PackageRecord package = zlib();
    package.epoch = 2;
    install(test.database(), package);
    CHECK(PackageStore(test.database()).find_providers("zlib").value()[0].version == "2:1.3.1-1");
}

TEST_CASE("dependents are found with the dependency as declared", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib());
    install(test.database(), curl());
    PackageStore store(test.database());

    const auto on_glibc = store.find_dependents("glibc").value();
    REQUIRE(on_glibc.size() == 1);
    CHECK(on_glibc[0].package_name == "zlib");
    CHECK(on_glibc[0].dependency.op == ">=");
    CHECK(on_glibc[0].dependency.version == "2.40");

    const auto on_libz = store.find_dependents("so:libz.so.1").value();
    REQUIRE(on_libz.size() == 1);
    CHECK(on_libz[0].package_name == "curl");
}

TEST_CASE("an orphan is a dependency nothing requires anymore", "[db]") {
    kpb::tests::TestDatabase test;
    install(test.database(), zlib()); // installed as a dependency, provides so:libz.so.1
    PackageStore store(test.database());

    CHECK(store.find_orphans().value() == std::vector<std::string>{"zlib"});

    install(test.database(), curl()); // depends on so:libz.so.1, which zlib provides
    CHECK(store.find_orphans().value().empty());

    REQUIRE(store.remove("curl"));
    CHECK(store.find_orphans().value() == std::vector<std::string>{"zlib"});
}
