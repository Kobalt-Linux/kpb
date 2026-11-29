// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/version_comparison.hpp"

#include <string_view>

#include <catch2/catch_test_macros.hpp>

using kpb::version::PkgrelPolicy;
using kpb::version::Version;

namespace {

Version full(std::string_view text) {
    return Version::parse(text, PkgrelPolicy::Required).value();
}

Version partial(std::string_view text) {
    return Version::parse(text, PkgrelPolicy::Optional).value();
}

} // namespace

TEST_CASE("epoch takes precedence over pkgver", "[version]") {
    CHECK(std::is_gt(kpb::version::compare(full("1:0.1-1"), full("2.0-1"))));
}

TEST_CASE("pkgrel breaks ties between equal pkgver", "[version]") {
    CHECK(std::is_lt(kpb::version::compare(full("1.0-1"), full("1.0-2"))));
    CHECK(std::is_gt(kpb::version::compare(full("1.0-10"), full("1.0-9"))));
}

TEST_CASE("pkgrel is ignored when one side has none", "[version]") {
    CHECK(std::is_eq(kpb::version::compare(full("2.40-3"), partial("2.40"))));
}

TEST_CASE("pkgver decides before pkgrel", "[version]") {
    CHECK(std::is_gt(kpb::version::compare(full("1.1-1"), full("1.0-9"))));
}
