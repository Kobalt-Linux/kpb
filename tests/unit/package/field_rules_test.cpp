// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/field_rules.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace kpb::package;

TEST_CASE("package paths are relative and clean", "[package]") {
    CHECK(is_valid_package_path("usr"));
    CHECK(is_valid_package_path("usr/lib/libz.so.1"));
    CHECK(is_valid_package_path("usr/share/doc/café"));

    CHECK_FALSE(is_valid_package_path(""));
    CHECK_FALSE(is_valid_package_path("/usr"));
    CHECK_FALSE(is_valid_package_path("usr/"));
    CHECK_FALSE(is_valid_package_path("usr//lib"));
    CHECK_FALSE(is_valid_package_path("usr/./lib"));
    CHECK_FALSE(is_valid_package_path("usr/../etc"));
    CHECK_FALSE(is_valid_package_path(".."));
    CHECK_FALSE(is_valid_package_path("usr/a\tb"));
    CHECK_FALSE(is_valid_package_path("usr/a\nb"));
    CHECK_FALSE(is_valid_package_path("usr/\xC3"));
}

TEST_CASE("the parent of a package path", "[package]") {
    CHECK(parent_of("usr/lib/libz.so") == "usr/lib");
    CHECK(parent_of("usr").empty());
}

TEST_CASE("account names follow the sysusers.d rule", "[package]") {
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

TEST_CASE("architectures and licenses", "[package]") {
    CHECK(is_valid_arch("x86_64"));
    CHECK(is_valid_arch("any"));
    CHECK_FALSE(is_valid_arch("x86-64"));
    CHECK_FALSE(is_valid_arch(""));

    CHECK(is_valid_license_id("GPL-3.0-or-later"));
    CHECK(is_valid_license_id("LicenseRef-Kobalt"));
    CHECK(is_valid_license_id("GPL-2.0+"));
    CHECK_FALSE(is_valid_license_id("MIT OR Apache-2.0"));
    CHECK_FALSE(is_valid_license_id(""));
}
