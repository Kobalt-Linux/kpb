// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/pkgver_rules.hpp"

#include <catch2/catch_test_macros.hpp>

using kpb::version::is_valid_pkgver;

TEST_CASE("valid pkgver strings", "[version]") {
    CHECK(is_valid_pkgver("1"));
    CHECK(is_valid_pkgver("1.3.1"));
    CHECK(is_valid_pkgver("1.0rc1"));
    CHECK(is_valid_pkgver("1.2.git5"));
    CHECK(is_valid_pkgver("2024_12_01"));
    CHECK(is_valid_pkgver("A1b2"));
}

TEST_CASE("pkgver rejects characters outside [A-Za-z0-9._]", "[version]") {
    CHECK_FALSE(is_valid_pkgver(""));
    CHECK_FALSE(is_valid_pkgver("1.0~rc1"));
    CHECK_FALSE(is_valid_pkgver("1.2+git5"));
    CHECK_FALSE(is_valid_pkgver("1:0"));
    CHECK_FALSE(is_valid_pkgver("1-0"));
    CHECK_FALSE(is_valid_pkgver("1 0"));
}

TEST_CASE("pkgver must start and end with a letter or digit", "[version]") {
    CHECK_FALSE(is_valid_pkgver(".1"));
    CHECK_FALSE(is_valid_pkgver("1."));
    CHECK_FALSE(is_valid_pkgver("_1"));
}

TEST_CASE("pkgver rejects consecutive separators", "[version]") {
    CHECK_FALSE(is_valid_pkgver("1..0"));
    CHECK_FALSE(is_valid_pkgver("1._0"));
}
