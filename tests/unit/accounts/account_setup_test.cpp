// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/account_setup.hpp"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <sys/wait.h>
#include <unistd.h>

#include "accounts/account_files_lock.hpp"
#include "accounts/system_id_ranges.hpp"
#include "accounts/sysusers_parser.hpp"
#include "temporary_directory.hpp"
#include "test_etc.hpp"

using kpb::accounts::AccountFilesLock;
using kpb::core::ErrorCode;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

} // namespace

TEST_CASE("accounts are created on an empty root", "[accounts]") {
    const kpb::tests::TemporaryDirectory root;
    const auto parsed =
        kpb::accounts::parse_sysusers({.file_name = "kobalt-filesystem.conf",
                                       .text = "u root 0 - /root /bin/bash\nu kpb-user 90\n"})
            .value();
    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    REQUIRE(kpb::accounts::create_missing_accounts(opened, parsed.entries));

    CHECK(std::filesystem::status(root.path() / "etc").permissions() ==
          (std::filesystem::perms::owner_all | std::filesystem::perms::group_read |
           std::filesystem::perms::group_exec | std::filesystem::perms::others_read |
           std::filesystem::perms::others_exec));
    CHECK(read(root.path() / "etc" / "passwd") ==
          "root:x:0:0::/root:/bin/bash\nkpb-user:x:90:90::/:/usr/bin/nologin\n");
    CHECK(read(root.path() / "etc" / "group") == "root:x:0:\nkpb-user:x:90:\n");
}

TEST_CASE("login.defs sets the ranges, with 100-999 by default (D31)", "[accounts]") {
    const kpb::tests::TestEtc etc;
    const auto defaults = kpb::accounts::read_system_id_ranges(etc.root()).value();
    CHECK(defaults.uid_min == 100);
    CHECK(defaults.gid_max == 999);

    std::ofstream(etc.path() / "login.defs") << "# comment\nSYS_UID_MIN 200\nSYS_UID_MAX\t500\n"
                                                "UID_MIN 1000\n";
    const auto read_back = kpb::accounts::read_system_id_ranges(etc.root()).value();
    CHECK(read_back.uid_min == 200);
    CHECK(read_back.uid_max == 500);
    CHECK(read_back.gid_min == 100);

    std::ofstream(etc.path() / "login.defs") << "SYS_GID_MAX many\n";
    CHECK(kpb::accounts::read_system_id_ranges(etc.root()).error().code() ==
          ErrorCode::LoginDefsInvalid);
}

namespace {

/// Runs in a child process: takes the lock, reports through `report`, then
/// keeps the lock for two seconds.
[[noreturn]] void hold_lock_in_child(const kpb::fs::RootDirectory& root, int report) {
    const auto lock = AccountFilesLock::acquire(root);
    const char signal = lock ? 'y' : 'n';
    if (::write(report, &signal, 1) != 1) {
        ::_exit(1);
    }
    ::sleep(2);
    ::_exit(0);
}

} // namespace

// fcntl locks belong to a process, so the holder has to be another process.
TEST_CASE("the account files lock waits for another holder and then gives up", "[accounts]") {
    const kpb::tests::TestEtc etc;
    std::array<int, 2> ready{};
    REQUIRE(::pipe(ready.data()) == 0);

    const pid_t child = ::fork();
    REQUIRE(child >= 0);
    if (child == 0) {
        hold_lock_in_child(etc.root(), ready[1]);
    }

    char signal = 0;
    REQUIRE(::read(ready[0], &signal, 1) == 1);
    REQUIRE(signal == 'y');

    const auto blocked = AccountFilesLock::acquire(etc.root(), std::chrono::milliseconds(300));
    REQUIRE_FALSE(blocked);
    CHECK(blocked.error().code() == ErrorCode::AccountsLockTimeout);

    int status = 0;
    ::waitpid(child, &status, 0);
    CHECK(AccountFilesLock::acquire(etc.root(), std::chrono::milliseconds(300)));
    ::close(ready[0]);
    ::close(ready[1]);
}

TEST_CASE("accounts never leave the root through a symlinked etc (D181)", "[accounts]") {
    const kpb::tests::TemporaryDirectory root;
    const kpb::tests::TemporaryDirectory host_etc;
    std::filesystem::create_directory_symlink(host_etc.path(), root.path() / "etc");
    const auto parsed =
        kpb::accounts::parse_sysusers({.file_name = "x.conf", .text = "u daemonx -\n"}).value();
    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    // The absolute target is looked up inside the root, where it does not exist.
    CHECK_FALSE(kpb::accounts::create_missing_accounts(opened, parsed.entries));
    CHECK(std::filesystem::is_empty(host_etc.path()));
}
