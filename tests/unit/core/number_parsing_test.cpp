// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/number_parsing.hpp"

#include <catch2/catch_test_macros.hpp>

using kpb::core::parse_decimal_uint64;

TEST_CASE("parse_decimal_uint64 accepts plain digits", "[core]") {
    CHECK(parse_decimal_uint64("0") == 0U);
    CHECK(parse_decimal_uint64("42") == 42U);
    CHECK(parse_decimal_uint64("007") == 7U);
    CHECK(parse_decimal_uint64("18446744073709551615") == 18446744073709551615U);
}

TEST_CASE("parse_decimal_uint64 rejects anything else", "[core]") {
    CHECK_FALSE(parse_decimal_uint64(""));
    CHECK_FALSE(parse_decimal_uint64("+1"));
    CHECK_FALSE(parse_decimal_uint64("-1"));
    CHECK_FALSE(parse_decimal_uint64(" 1"));
    CHECK_FALSE(parse_decimal_uint64("1.5"));
    CHECK_FALSE(parse_decimal_uint64("18446744073709551616"));
}
