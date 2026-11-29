// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/database_directory.hpp"

#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>

#include "db/database_paths.hpp"
#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::db::prepare_database_directory;

namespace {

constexpr auto mode_0755 = std::filesystem::perms::owner_all | std::filesystem::perms::group_read |
                           std::filesystem::perms::group_exec |
                           std::filesystem::perms::others_read |
                           std::filesystem::perms::others_exec;

std::filesystem::perms permissions_of(const std::filesystem::path& path) {
    return std::filesystem::status(path).permissions();
}

} // namespace

TEST_CASE("an empty root gets every level with mode 0755", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    const mode_t previous_umask = ::umask(0077);
    const auto prepared = prepare_database_directory(root.path());
    ::umask(previous_umask);

    REQUIRE(prepared);
    CHECK(permissions_of(root.path() / "var") == mode_0755);
    CHECK(permissions_of(root.path() / "var" / "lib") == mode_0755);
    CHECK(permissions_of(kpb::db::database_directory(root.path())) == mode_0755);
}

TEST_CASE("existing directories are left as they are", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    const auto var = root.path() / "var";
    std::filesystem::create_directory(var);
    std::filesystem::permissions(var, std::filesystem::perms::owner_all,
                                 std::filesystem::perm_options::replace);

    REQUIRE(prepare_database_directory(root.path()));
    CHECK(permissions_of(var) == std::filesystem::perms::owner_all);
    CHECK(std::filesystem::is_directory(kpb::db::database_directory(root.path())));
}

TEST_CASE("preparing twice is harmless", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    REQUIRE(prepare_database_directory(root.path()));
    CHECK(prepare_database_directory(root.path()));
}

TEST_CASE("a file in the way is reported", "[db]") {
    const kpb::tests::TemporaryDirectory root;
    std::filesystem::create_directories(root.path() / "var");
    std::ofstream(root.path() / "var" / "lib") << "not a directory";

    const auto prepared = prepare_database_directory(root.path());
    REQUIRE_FALSE(prepared);
    CHECK(prepared.error().code() == ErrorCode::DirectoryCreationFailed);
}
