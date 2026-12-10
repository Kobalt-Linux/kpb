// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/sysusers_application.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "accounts/sysusers_parser.hpp"
#include "temporary_directory.hpp"
#include "test_etc.hpp"

using kpb::accounts::AccountFiles;
using kpb::accounts::apply_sysusers;
using kpb::accounts::SystemIdRanges;
using kpb::core::ErrorCode;

namespace {

/// Account files in a temporary /etc, optionally seeded.
struct Etc {
    kpb::tests::TestEtc directory;

    void seed(const std::string& name, const std::string& contents) const {
        std::ofstream(directory.path() / name) << contents;
    }

    [[nodiscard]] AccountFiles load() const { return AccountFiles::load(directory.root()).value(); }
};

kpb::core::Expected<void> apply(AccountFiles& files, const std::string& sysusers,
                                SystemIdRanges ranges = {}) {
    const auto parsed =
        kpb::accounts::parse_sysusers({.file_name = "test.conf", .text = sysusers}).value();
    return apply_sysusers(files, parsed.entries, ranges);
}

} // namespace

TEST_CASE("fixed IDs are used as declared", "[accounts]") {
    const Etc etc;
    auto files = etc.load();
    REQUIRE(apply(files, "g tty 5\nu kpb-user 90\n"));
    CHECK(files.gid_of("tty") == 5U);
    CHECK(files.uid_of("kpb-user") == 90U);
    CHECK(files.gid_of("kpb-user") == 90U); // same-name group, same number
}

TEST_CASE("automatic IDs come from the top of the range", "[accounts]") {
    const Etc etc;
    auto files = etc.load();
    REQUIRE(apply(files, "g first -\ng second -\n"));
    CHECK(files.gid_of("first") == 999U);
    CHECK(files.gid_of("second") == 998U);
}

TEST_CASE("a user and its group share the highest number free in both (D96)", "[accounts]") {
    const Etc etc;
    etc.seed("passwd", "taken:x:999:999::/:/usr/bin/nologin\n");
    etc.seed("group", "other:x:998:\n");
    auto files = etc.load();
    REQUIRE(apply(files, "u postgres -\n"));
    // 999 is a used UID and 998 a used GID: 997 is the highest free in both.
    CHECK(files.uid_of("postgres") == 997U);
    CHECK(files.gid_of("postgres") == 997U);
}

TEST_CASE("the ranges come from the caller (login.defs)", "[accounts]") {
    const Etc etc;
    auto files = etc.load();
    REQUIRE(apply(files, "u svc -\n",
                  SystemIdRanges{.uid_min = 200, .uid_max = 300, .gid_min = 200, .gid_max = 300}));
    CHECK(files.uid_of("svc") == 300U);
}

TEST_CASE("an existing account is left as it is (D97)", "[accounts]") {
    const Etc etc;
    etc.seed("passwd", "postgres:x:500:500::/:/bin/sh\n");
    etc.seed("group", "postgres:x:500:\n");
    auto files = etc.load();
    REQUIRE(apply(files, "u postgres 64001\n"));
    CHECK(files.uid_of("postgres") == 500U);
}

TEST_CASE("a fixed ID taken by another account is an error (D97)", "[accounts]") {
    const Etc etc;
    etc.seed("group", "games:x:50:\n");
    auto files = etc.load();
    const auto applied = apply(files, "g lock 50\n");
    REQUIRE_FALSE(applied);
    CHECK(applied.error().code() == ErrorCode::AccountsIdConflict);
}

TEST_CASE("N:group selects an existing primary group", "[accounts]") {
    const Etc etc;
    auto files = etc.load();
    REQUIRE(apply(files, "g nogroup 65534\nu nobody 65534:nogroup\n"));
    CHECK(files.uid_of("nobody") == 65534U);
    CHECK_FALSE(files.has_group("nobody"));

    auto again = etc.load();
    const auto unknown = apply(again, "u ghost 70:nowhere\n");
    REQUIRE_FALSE(unknown);
    CHECK(unknown.error().code() == ErrorCode::AccountsUnknownGroup);
}

TEST_CASE("groups come before users whatever the line order", "[accounts]") {
    const Etc etc;
    auto files = etc.load();
    REQUIRE(apply(files, "u daemon 6:daemon\ng daemon 6\n"));
    CHECK(files.gid_of("daemon") == 6U);
}

TEST_CASE("m adds memberships and needs both accounts", "[accounts]") {
    const Etc etc;
    auto files = etc.load();
    REQUIRE(apply(files, "g wheel 97\nm root wheel\n"));
    REQUIRE(files.save());
    std::ifstream group(etc.directory.path() / "group");
    std::string line;
    std::getline(group, line);
    CHECK(line == "wheel:x:97:root");

    auto again = etc.load();
    CHECK(apply(again, "m ghost wheel\n").error().code() == ErrorCode::AccountsUnknownUser);
    CHECK(apply(again, "m root nowhere\n").error().code() == ErrorCode::AccountsUnknownGroup);
}

TEST_CASE("a full range is reported", "[accounts]") {
    const Etc etc;
    auto files = etc.load();
    const SystemIdRanges tiny{.uid_min = 100, .uid_max = 100, .gid_min = 100, .gid_max = 100};
    REQUIRE(apply(files, "g first -\n", tiny));
    const auto second = apply(files, "g second -\n", tiny);
    REQUIRE_FALSE(second);
    CHECK(second.error().code() == ErrorCode::AccountsIdsExhausted);
}
