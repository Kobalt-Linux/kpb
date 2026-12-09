// SPDX-License-Identifier: GPL-3.0-or-later
#include "process/user_switch.hpp"

#include <string>

#include <catch2/catch_test_macros.hpp>
#include <unistd.h>

using kpb::core::ErrorCode;
using kpb::process::run_as_user;

TEST_CASE("without root, giving up privileges fails before the work runs", "[process]") {
    if (::geteuid() == 0) {
        SKIP("needs to run without root");
    }
    const kpb::process::UserIds self{.uid = ::getuid(), .gid = ::getgid()};
    bool ran = false;
    const auto result = run_as_user(self, [&] {
        ran = true;
        return std::string("ran");
    });
    REQUIRE_FALSE(result);
    CHECK(result.error().code() == ErrorCode::PrivilegeDropFailed);
    CHECK_FALSE(ran);
}

TEST_CASE("an unknown user is not found", "[process]") {
    CHECK_FALSE(kpb::process::find_user("kpb-no-such-user"));
    CHECK(kpb::process::find_user("root"));
}
