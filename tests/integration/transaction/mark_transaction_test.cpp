// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/mark_transaction.hpp"

#include <catch2/catch_test_macros.hpp>

#include "db/database.hpp"
#include "db/database_paths.hpp"
#include "db/package_store.hpp"
#include "db/transaction_log.hpp"
#include "test_root.hpp"

using kpb::core::ErrorCode;
using kpb::db::InstallReason;
using kpb::tests::TestPackage;
using kpb::tests::TestRoot;
using kpb::transaction::mark_packages;
using kpb::transaction::MarkOptions;

namespace {

TestPackage named(const std::string& name) {
    TestPackage package;
    package.name = name;
    return package;
}

InstallReason reason_of(const TestRoot& root, const std::string& name) {
    auto database = kpb::db::Database::open_read_only(kpb::db::database_file(root.path())).value();
    kpb::db::PackageStore store(database);
    const auto found = store.find(name).value();
    REQUIRE(found);
    return found.value_or(kpb::db::PackageRecord{}).reason;
}

std::size_t history_size(const TestRoot& root) {
    auto database = kpb::db::Database::open_read_only(kpb::db::database_file(root.path())).value();
    kpb::db::TransactionLog log(database);
    return log.history().value().size();
}

} // namespace

TEST_CASE("mark changes the reason and records it (D42, D54)", "[integration]") {
    const TestRoot root;
    root.install({root.package(named("lib")), root.package(named("tool"))});
    const auto marked = mark_packages({.root = root.path(),
                                       .names = {"lib", "tool"},
                                       .reason = InstallReason::Dependency,
                                       .command = "kpb mark lib tool --deps"});
    REQUIRE(marked);
    CHECK(marked->transaction_id != 0);
    CHECK(reason_of(root, "lib") == InstallReason::Dependency);
    CHECK(reason_of(root, "tool") == InstallReason::Dependency);

    auto database = kpb::db::Database::open_read_only(kpb::db::database_file(root.path())).value();
    kpb::db::TransactionLog log(database);
    const auto entry = log.history().value().back();
    CHECK(entry.command == "kpb mark lib tool --deps");
    REQUIRE(entry.items.size() == 2);
    CHECK(entry.items.front().action == kpb::db::TransactionAction::Mark);
    CHECK(entry.items.front().old_reason == InstallReason::Explicit);
    CHECK(entry.items.front().new_reason == InstallReason::Dependency);
}

TEST_CASE("marking with the reason a package already has records nothing", "[integration]") {
    const TestRoot root;
    root.install({root.package(named("tool"))});
    const std::size_t before = history_size(root);
    const auto marked = mark_packages({.root = root.path(),
                                       .names = {"tool"},
                                       .reason = InstallReason::Explicit,
                                       .command = "kpb mark tool --explicit"});
    REQUIRE(marked);
    CHECK(marked->transaction_id == 0);
    CHECK(history_size(root) == before);
}

TEST_CASE("marking a missing or repeated package fails", "[integration]") {
    const TestRoot root;
    root.install({root.package(named("tool"))});
    const MarkOptions missing{.root = root.path(),
                              .names = {"tool", "ghost"},
                              .reason = InstallReason::Dependency,
                              .command = {}};
    CHECK(mark_packages(missing).error().code() == ErrorCode::PackageNotFound);
    CHECK(reason_of(root, "tool") == InstallReason::Explicit);

    const MarkOptions repeated{.root = root.path(),
                               .names = {"tool", "tool"},
                               .reason = InstallReason::Dependency,
                               .command = {}};
    CHECK(mark_packages(repeated).error().code() == ErrorCode::TransactionDuplicatePackage);
}
