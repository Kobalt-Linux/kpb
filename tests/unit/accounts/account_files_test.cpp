// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/account_files.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::accounts::AccountFiles;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

void write(const std::filesystem::path& file, const std::string& contents) {
    std::ofstream(file) << contents;
}

std::filesystem::perms mode_of(const std::filesystem::path& file) {
    return std::filesystem::status(file).permissions();
}

constexpr auto mode_0644 = std::filesystem::perms::owner_read |
                           std::filesystem::perms::owner_write |
                           std::filesystem::perms::group_read | std::filesystem::perms::others_read;
constexpr auto mode_0600 = std::filesystem::perms::owner_read | std::filesystem::perms::owner_write;

} // namespace

TEST_CASE("root is built in even without passwd (D31)", "[accounts]") {
    const kpb::tests::TemporaryDirectory etc;
    const auto files = AccountFiles::load(etc.path()).value();
    CHECK(files.uid_of("root") == 0U);
    CHECK(files.gid_of("root") == 0U);
    CHECK_FALSE(files.has_user("root"));
    CHECK_FALSE(files.uid_of("daemon"));
}

TEST_CASE("new files are created with the D98 modes", "[accounts]") {
    const kpb::tests::TemporaryDirectory etc;
    auto files = AccountFiles::load(etc.path()).value();
    files.add_group("postgres", 999);
    files.add_user("postgres", 999, 999, "PostgreSQL", "/var/lib/postgres", "/usr/bin/nologin");
    REQUIRE(files.save());

    CHECK(read(etc.path() / "passwd") ==
          "postgres:x:999:999:PostgreSQL:/var/lib/postgres:/usr/bin/nologin\n");
    CHECK(read(etc.path() / "group") == "postgres:x:999:\n");
    CHECK(read(etc.path() / "shadow") == "postgres:!*:::::::\n");
    CHECK_FALSE(std::filesystem::exists(etc.path() / "gshadow"));

    CHECK(mode_of(etc.path() / "passwd") == mode_0644);
    CHECK(mode_of(etc.path() / "group") == mode_0644);
    CHECK(mode_of(etc.path() / "shadow") == mode_0600);
}

TEST_CASE("existing lines are kept exactly, unknown ones included", "[accounts]") {
    const kpb::tests::TemporaryDirectory etc;
    write(etc.path() / "passwd", "root:x:0:0::/root:/bin/bash\n# a comment\nbroken line\n");
    write(etc.path() / "group", "root:x:0:\naudio:x:11:alice\n");
    std::filesystem::permissions(etc.path() / "passwd", std::filesystem::perms::owner_read |
                                                            std::filesystem::perms::owner_write);

    auto files = AccountFiles::load(etc.path()).value();
    CHECK(files.has_user("root"));
    CHECK(files.gid_of("audio") == 11U);
    files.add_user("bob", 1001, 11, "", "/", "/usr/bin/nologin");
    REQUIRE(files.save());

    CHECK(read(etc.path() / "passwd") == "root:x:0:0::/root:/bin/bash\n# a comment\nbroken "
                                         "line\nbob:x:1001:11::/:/usr/bin/nologin\n");
    // The file kept its own mode instead of getting 0644.
    CHECK(mode_of(etc.path() / "passwd") == mode_0600);
    // group did not change, so it was not rewritten.
    CHECK(read(etc.path() / "group") == "root:x:0:\naudio:x:11:alice\n");
}

TEST_CASE("members are added once, to group and gshadow", "[accounts]") {
    const kpb::tests::TemporaryDirectory etc;
    write(etc.path() / "group", "audio:x:11:alice\nvideo:x:12:\n");
    write(etc.path() / "gshadow", "audio:!::alice\nvideo:!::\n");

    auto files = AccountFiles::load(etc.path()).value();
    files.add_member("audio", "bob");
    files.add_member("audio", "bob");
    files.add_member("video", "bob");
    files.add_group("wheel", 97);
    REQUIRE(files.save());

    CHECK(read(etc.path() / "group") == "audio:x:11:alice,bob\nvideo:x:12:bob\nwheel:x:97:\n");
    CHECK(read(etc.path() / "gshadow") == "audio:!::alice,bob\nvideo:!::bob\nwheel:!*::\n");
}

TEST_CASE("used IDs are known", "[accounts]") {
    const kpb::tests::TemporaryDirectory etc;
    write(etc.path() / "passwd", "daemon:x:6:6::/:/usr/bin/nologin\n");
    write(etc.path() / "group", "daemon:x:6:\n");
    const auto files = AccountFiles::load(etc.path()).value();
    CHECK(files.is_uid_used(6));
    CHECK(files.is_gid_used(6));
    CHECK_FALSE(files.is_uid_used(7));
    CHECK(files.group_name_of(6) == "daemon");
}
