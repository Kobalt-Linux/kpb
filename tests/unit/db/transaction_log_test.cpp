// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/transaction_log.hpp"

#include <array>
#include <optional>
#include <string>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "db/database.hpp"
#include "test_database.hpp"

using kpb::core::ErrorCode;
using kpb::db::Database;
using kpb::db::HookStatus;
using kpb::db::InstallReason;
using kpb::db::TransactionAction;
using kpb::db::TransactionItem;
using kpb::db::TransactionLog;
using kpb::db::TransactionStatus;

namespace {

TransactionItem version_change(TransactionAction action, std::string name,
                               std::optional<std::string> old_version,
                               std::optional<std::string> new_version) {
    TransactionItem item;
    item.action = action;
    item.name = std::move(name);
    item.old_version = std::move(old_version);
    item.new_version = std::move(new_version);
    return item;
}

std::array<TransactionItem, 2> upgrade_items() {
    return {
        version_change(TransactionAction::Upgrade, "zlib", "1.3.1-1", "1.3.2-1"),
        version_change(TransactionAction::Install, "curl", std::nullopt, "8.11.0-2"),
    };
}

} // namespace

TEST_CASE("a transaction is recorded as running with its items", "[db]") {
    kpb::tests::TestDatabase test;
    TransactionLog log(test.database());

    const auto id = log.begin("kpb install zlib curl", false, upgrade_items(), 1000);
    REQUIRE(id);

    const auto history = log.history().value();
    REQUIRE(history.size() == 1);
    CHECK(history[0].id == *id);
    CHECK(history[0].command == "kpb install zlib curl");
    CHECK(history[0].status == TransactionStatus::Running);
    CHECK_FALSE(history[0].finished_at);
    CHECK_FALSE(history[0].break_deps);
    REQUIRE(history[0].items.size() == 2);
    CHECK(history[0].items[0].action == TransactionAction::Upgrade);
    CHECK(history[0].items[0].old_version == "1.3.1-1");
    CHECK(history[0].items[1].name == "curl");
}

TEST_CASE("running transactions are found until they finish", "[db]") {
    kpb::tests::TestDatabase test;
    TransactionLog log(test.database());
    const auto id = log.begin("kpb install zlib", true, upgrade_items(), 1000).value();

    CHECK(log.find_running().value().size() == 1);

    REQUIRE(log.finish(id, TransactionStatus::Done, 1010));
    CHECK(log.find_running().value().empty());

    const auto entry = log.history().value().front();
    CHECK(entry.status == TransactionStatus::Done);
    CHECK(entry.finished_at == 1010);
    CHECK(entry.break_deps);
}

TEST_CASE("a done transaction never turns failed (D190)", "[db]") {
    kpb::tests::TestDatabase test;
    TransactionLog log(test.database());
    const auto id = log.begin("kpb install zlib", false, upgrade_items(), 1000).value();
    REQUIRE(log.finish(id, TransactionStatus::Done, 1010));

    REQUIRE(log.finish(id, TransactionStatus::Failed, 1020));
    const auto entry = log.history().value().front();
    CHECK(entry.status == TransactionStatus::Done);
    CHECK(entry.finished_at == 1010);
}

TEST_CASE("finishing an unknown transaction is reported", "[db]") {
    kpb::tests::TestDatabase test;
    const auto finished = TransactionLog(test.database()).finish(42, TransactionStatus::Done, 1);
    REQUIRE_FALSE(finished);
    CHECK(finished.error().code() == ErrorCode::TransactionNotFound);
}

TEST_CASE("a mark records the old and new reasons", "[db]") {
    kpb::tests::TestDatabase test;
    TransactionLog log(test.database());
    TransactionItem item;
    item.action = TransactionAction::Mark;
    item.name = "zlib";
    item.old_reason = InstallReason::Dependency;
    item.new_reason = InstallReason::Explicit;
    const std::array<TransactionItem, 1> mark = {item};
    REQUIRE(log.begin("kpb mark zlib --explicit", false, mark, 5));

    const auto recorded = log.history().value().front().items.front();
    CHECK(recorded.action == TransactionAction::Mark);
    CHECK(recorded.old_reason == InstallReason::Dependency);
    CHECK(recorded.new_reason == InstallReason::Explicit);
    CHECK_FALSE(recorded.old_version);
}

TEST_CASE("pending hooks are found until they run", "[db]") {
    kpb::tests::TestDatabase test;
    TransactionLog log(test.database());
    const auto id = log.begin("kpb install zlib", false, upgrade_items(), 1000).value();
    const std::array<std::string, 2> hooks = {"30-ldconfig.hook", "40-fontcache.hook"};
    REQUIRE(log.add_pending_hooks(id, hooks));

    REQUIRE(log.set_hook_status(id, "30-ldconfig.hook", HookStatus::Done));

    const auto pending = log.find_pending_hooks().value();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].transaction_id == id);
    CHECK(pending[0].hook == "40-fontcache.hook");
}
