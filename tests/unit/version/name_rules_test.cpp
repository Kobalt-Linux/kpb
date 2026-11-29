// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/name_rules.hpp"

#include <catch2/catch_test_macros.hpp>

using kpb::version::is_valid_package_name;
using kpb::version::is_valid_relation_name;

TEST_CASE("valid package names", "[version]") {
    CHECK(is_valid_package_name("glibc"));
    CHECK(is_valid_package_name("acct-user-postgres"));
    CHECK(is_valid_package_name("libsigcxx"));
    CHECK(is_valid_package_name("python3.12"));
    CHECK(is_valid_package_name("0ad"));
}

TEST_CASE("package names reject anything outside the pkgname rule", "[version]") {
    CHECK_FALSE(is_valid_package_name(""));
    CHECK_FALSE(is_valid_package_name("libsigc++"));
    CHECK_FALSE(is_valid_package_name("Glibc"));
    CHECK_FALSE(is_valid_package_name("-glibc"));
    CHECK_FALSE(is_valid_package_name(".glibc"));
    CHECK_FALSE(is_valid_package_name("gl ibc"));
}

TEST_CASE("relation names accept package and virtual names", "[version]") {
    CHECK(is_valid_relation_name("glibc"));
    CHECK(is_valid_relation_name("sh"));
}

TEST_CASE("relation names accept so: library names", "[version]") {
    CHECK(is_valid_relation_name("so:libz.so.1"));
    CHECK(is_valid_relation_name("so:libstdc++.so.6"));
    CHECK(is_valid_relation_name("so:libX11.so.6"));
}

TEST_CASE("so: names need a well-formed soname", "[version]") {
    CHECK_FALSE(is_valid_relation_name("so:"));
    CHECK_FALSE(is_valid_relation_name("so:lib z.so"));
    CHECK_FALSE(is_valid_relation_name("so:lib:z.so"));
}

TEST_CASE("other prefixes are not special", "[version]") {
    CHECK_FALSE(is_valid_relation_name("user:postgres"));
}
