// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/pkgver_comparison.hpp"

#include <array>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

using kpb::version::compare_pkgver;

namespace {

bool is_older(std::string_view first, std::string_view second) {
    return std::is_lt(compare_pkgver(first, second)) && std::is_gt(compare_pkgver(second, first));
}

bool is_equivalent(std::string_view first, std::string_view second) {
    return std::is_eq(compare_pkgver(first, second)) && std::is_eq(compare_pkgver(second, first));
}

} // namespace

TEST_CASE("ordering example from the specification", "[version]") {
    // docs/spec/versoes.md: 1.0a < 1.0alpha < 1.0b < 1.0rc1 < 1.0 < 1.0.a < 1.0.1
    constexpr std::array<std::string_view, 7> ordered = {
        "1.0a", "1.0alpha", "1.0b", "1.0rc1", "1.0", "1.0.a", "1.0.1",
    };
    for (std::size_t older = 0; older < ordered.size(); ++older) {
        for (std::size_t newer = older + 1; newer < ordered.size(); ++newer) {
            INFO(ordered[older] << " < " << ordered[newer]);
            CHECK(is_older(ordered[older], ordered[newer]));
        }
    }
}

TEST_CASE("numeric segments compare by value", "[version]") {
    CHECK(is_older("1.2", "1.10"));
    CHECK(is_older("1.0", "1.0.1"));
    CHECK(is_equivalent("1.01", "1.1"));
    CHECK(is_older("20241201123045", "20241201123046"));
    CHECK(is_older("99999999999999999999", "100000000000000000000"));
}

TEST_CASE("snapshots after a release are newer", "[version]") {
    CHECK(is_older("1.2", "1.2.git5"));
}

TEST_CASE("separators are equivalent to each other", "[version]") {
    CHECK(is_equivalent("1.0", "1_0"));
    CHECK(is_equivalent("1.0", "1.0"));
}

TEST_CASE("numeric segments are newer than alphabetic ones", "[version]") {
    CHECK(is_older("1.a", "1.1"));
}

TEST_CASE("letters compare case-sensitively in ASCII order", "[version]") {
    CHECK(is_older("1.0A", "1.0a"));
}

TEST_CASE("a separator where the other version has none is newer", "[version]") {
    // D68: as in pacman, the version with a separator is newer.
    CHECK(is_older("1a", "1.a"));
}
