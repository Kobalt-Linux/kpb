// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/version.hpp"

#include <catch2/catch_test_macros.hpp>

using kpb::core::ErrorCode;
using kpb::version::PkgrelPolicy;
using kpb::version::Version;

TEST_CASE("a full version is parsed into its parts", "[version]") {
    const auto version = Version::parse("1:1.3.1-2", PkgrelPolicy::Required);
    REQUIRE(version);
    CHECK(version->epoch() == 1U);
    CHECK(version->pkgver() == "1.3.1");
    CHECK(version->pkgrel() == 2U);
    CHECK(version->to_string() == "1:1.3.1-2");
}

TEST_CASE("a missing epoch means epoch 0", "[version]") {
    const auto version = Version::parse("1.3.1-1", PkgrelPolicy::Required);
    REQUIRE(version);
    CHECK(version->epoch() == 0U);
    CHECK(version->to_string() == "1.3.1-1");
}

TEST_CASE("pkgrel is required for package versions", "[version]") {
    const auto version = Version::parse("1.3.1", PkgrelPolicy::Required);
    REQUIRE_FALSE(version);
    CHECK(version.error().code() == ErrorCode::MissingPkgrel);
    CHECK(version.error().params().front() == "1.3.1");
}

TEST_CASE("pkgrel may be omitted inside constraints", "[version]") {
    const auto version = Version::parse("2.40", PkgrelPolicy::Optional);
    REQUIRE(version);
    CHECK_FALSE(version->pkgrel());
    CHECK(version->to_string() == "2.40");
}

TEST_CASE("pkgrel must be a positive integer", "[version]") {
    for (const char* text : {"1.0-0", "1.0-1.1", "1.0-", "1.0-x", "1.0-01"}) {
        INFO(text);
        const auto version = Version::parse(text, PkgrelPolicy::Required);
        REQUIRE_FALSE(version);
        CHECK(version.error().code() == ErrorCode::InvalidPkgrel);
    }
}

TEST_CASE("epoch must be a non-negative integer", "[version]") {
    for (const char* text : {":1.0-1", "x:1.0-1", "-1:1.0-1", "01:1.0-1"}) {
        INFO(text);
        const auto version = Version::parse(text, PkgrelPolicy::Required);
        REQUIRE_FALSE(version);
        CHECK(version.error().code() == ErrorCode::InvalidEpoch);
    }
}

TEST_CASE("an invalid pkgver is rejected", "[version]") {
    for (const char* text : {"1.0~rc1-1", "1:2:3-1", "a-b-1", "-1", "1..0-1"}) {
        INFO(text);
        const auto version = Version::parse(text, PkgrelPolicy::Required);
        REQUIRE_FALSE(version);
        CHECK(version.error().code() == ErrorCode::InvalidPkgver);
    }
}

TEST_CASE("an explicit epoch 0 is rejected", "[version]") {
    for (const char* text : {"0:1.0-1", "0:1.0"}) {
        INFO(text);
        const auto version = Version::parse(text, PkgrelPolicy::Optional);
        REQUIRE_FALSE(version);
        CHECK(version.error().code() == ErrorCode::InvalidEpoch);
    }
}
