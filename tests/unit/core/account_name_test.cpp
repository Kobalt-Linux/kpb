// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/account_name.hpp"

#include <catch2/catch_test_macros.hpp>

using kpb::core::is_valid_account_name;

TEST_CASE("account names follow the sysusers.d rule", "[core]") {
    CHECK(is_valid_account_name("root"));
    CHECK(is_valid_account_name("kpb-user"));
    CHECK(is_valid_account_name("_apt"));
    CHECK(is_valid_account_name("user1"));
    CHECK_FALSE(is_valid_account_name(""));
    CHECK_FALSE(is_valid_account_name("1user"));
    CHECK_FALSE(is_valid_account_name("Root"));
    CHECK_FALSE(is_valid_account_name("-user"));
    CHECK_FALSE(is_valid_account_name("us er"));
}
