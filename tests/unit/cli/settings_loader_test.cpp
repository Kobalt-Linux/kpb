// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings_loader.hpp"

#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::cli::Identity;
using kpb::cli::load_build_settings;
using kpb::core::ErrorCode;

namespace {

/// A /etc/kpb and a home with ~/.config and ~/.cache.
struct ConfigTest {
    kpb::tests::TemporaryDirectory system;
    kpb::tests::TemporaryDirectory home;

    [[nodiscard]] Identity identity(bool is_root) const {
        return {.is_root = is_root,
                .working_directory = "/work",
                .cache_home = home.path() / ".cache",
                .config_home = home.path() / ".config"};
    }

    void write_user(std::string_view text) const {
        std::filesystem::create_directories(home.path() / ".config/kpb");
        std::ofstream(home.path() / ".config/kpb/build.conf") << text;
    }

    [[nodiscard]] auto load(bool is_root) const {
        return load_build_settings({.system_directory = system.path(), .general_file = {}},
                                   identity(is_root));
    }
};

} // namespace

TEST_CASE("without build.conf the defaults of D33 and D35 apply", "[cli]") {
    const ConfigTest test;
    const auto user = test.load(false);
    REQUIRE(user);
    CHECK(user->build_root == "/var/tmp");
    CHECK(user->package_destination == "/work");
    CHECK(user->source_cache == test.home.path() / ".cache/kpb/src");
    CHECK(user->system_root == "/");
    CHECK(user->compression_level == 19);
    CHECK(user->default_check);

    const auto root = test.load(true);
    REQUIRE(root);
    CHECK(root->package_destination == "/var/cache/kpb/pkg");
    CHECK(root->source_cache == "/var/cache/kpb/src");
}

TEST_CASE("the user's build.conf counts only when not root (D150)", "[cli]") {
    const ConfigTest test;
    std::ofstream(test.system.path() / "build.conf")
        << "CFLAGS = -O2\nPACKAGER = System\nOPTIONS = !check\n";
    test.write_user("PACKAGER = Me <me@example.org>\nPKGDEST = /srv/out\n");

    const auto user = test.load(false);
    REQUIRE(user);
    CHECK(user->flags.cflags == "-O2");
    CHECK(user->packager == "Me <me@example.org>");
    CHECK(user->package_destination == "/srv/out");
    CHECK_FALSE(user->default_check);

    const auto root = test.load(true);
    REQUIRE(root);
    CHECK(root->packager == "System");
    CHECK(root->package_destination == "/var/cache/kpb/pkg");
}

TEST_CASE("a broken build.conf or a missing --config file is an error", "[cli]") {
    const ConfigTest test;
    test.write_user("NOPE = 1\n");
    CHECK(test.load(false).error().code() == ErrorCode::ConfigUnknownKey);

    CHECK(kpb::cli::check_general_config(
              {.system_directory = test.system.path(), .general_file = {}}));
    CHECK(kpb::cli::check_general_config({.system_directory = test.system.path(),
                                          .general_file = test.system.path() / "other.conf"})
              .error()
              .code() == ErrorCode::FileOpenFailed);
}
