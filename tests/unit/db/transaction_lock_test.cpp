// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/transaction_lock.hpp"

#include <filesystem>
#include <optional>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::db::TransactionLock;

TEST_CASE("the lock is taken and the lock file is created", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto lock_file = directory.path() / "db.lck";

    const auto lock = TransactionLock::acquire(lock_file);
    REQUIRE(lock);
    CHECK(std::filesystem::exists(lock_file));
}

TEST_CASE("a second holder is refused while the lock is held", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto lock_file = directory.path() / "db.lck";

    const auto first = TransactionLock::acquire(lock_file);
    REQUIRE(first);

    // flock() locks belong to the open file description, so a second open in the
    // same process conflicts just as another process would.
    const auto second = TransactionLock::acquire(lock_file);
    REQUIRE_FALSE(second);
    CHECK(second.error().code() == ErrorCode::LockBusy);
}

TEST_CASE("the lock is released when its holder goes away", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto lock_file = directory.path() / "db.lck";

    {
        const auto first = TransactionLock::acquire(lock_file);
        REQUIRE(first);
    }
    CHECK(TransactionLock::acquire(lock_file));
}

TEST_CASE("a missing directory is reported as a lock failure", "[db]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto lock = TransactionLock::acquire(directory.path() / "missing" / "db.lck");
    REQUIRE_FALSE(lock);
    CHECK(lock.error().code() == ErrorCode::LockFailed);
}
