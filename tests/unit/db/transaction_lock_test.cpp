// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/transaction_lock.hpp"

#include <filesystem>
#include <fstream>
#include <optional>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"
#include "test_database.hpp"

using kpb::core::ErrorCode;
using kpb::db::TransactionLock;

namespace {

std::filesystem::path lock_file_of(const kpb::tests::TemporaryDirectory& root) {
    return root.path() / "var/lib/kpb/db.lck";
}

} // namespace

TEST_CASE("the lock is taken and the lock file is created with mode 0600 (D182)", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    const auto lock =
        TransactionLock::acquire(kpb::tests::prepared_database_directory(root.path()));
    REQUIRE(lock);
    REQUIRE(std::filesystem::exists(lock_file_of(root)));
    CHECK(std::filesystem::status(lock_file_of(root)).permissions() ==
          (std::filesystem::perms::owner_read | std::filesystem::perms::owner_write));
}

TEST_CASE("a lock file readable by everyone becomes 0600 (D182)", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    const auto directory = kpb::tests::prepared_database_directory(root.path());
    std::ofstream(lock_file_of(root)).close();
    std::filesystem::permissions(lock_file_of(root), std::filesystem::perms::owner_read |
                                                         std::filesystem::perms::owner_write |
                                                         std::filesystem::perms::group_read |
                                                         std::filesystem::perms::others_read);
    REQUIRE(TransactionLock::acquire(directory));
    CHECK((std::filesystem::status(lock_file_of(root)).permissions() &
           std::filesystem::perms::others_read) == std::filesystem::perms::none);
}

TEST_CASE("a second holder is refused while the lock is held", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    const auto directory = kpb::tests::prepared_database_directory(root.path());

    const auto first = TransactionLock::acquire(directory);
    REQUIRE(first);

    // flock() locks belong to the open file description, so a second open in the
    // same process conflicts just as another process would.
    const auto second = TransactionLock::acquire(directory);
    REQUIRE_FALSE(second);
    CHECK(second.error().code() == ErrorCode::LockBusy);
}

TEST_CASE("the lock is released when its holder goes away", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    const auto directory = kpb::tests::prepared_database_directory(root.path());
    {
        const auto first = TransactionLock::acquire(directory);
        REQUIRE(first);
    }
    CHECK(TransactionLock::acquire(directory));
}

TEST_CASE("a symlink in the place of the lock file is refused", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    const kpb::tests::TemporaryDirectory elsewhere;
    const auto directory = kpb::tests::prepared_database_directory(root.path());
    std::filesystem::create_symlink(elsewhere.path() / "target", lock_file_of(root));
    const auto lock = TransactionLock::acquire(directory);
    REQUIRE_FALSE(lock);
    CHECK(lock.error().code() == ErrorCode::LockFailed);
    CHECK_FALSE(std::filesystem::exists(elsewhere.path() / "target"));
}
