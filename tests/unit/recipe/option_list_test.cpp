// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/option_list.hpp"

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::core::ErrorCode;
using kpb::recipe::read_options;

namespace {

ErrorCode error_of(const std::vector<std::string>& options) {
    return read_options(options).error().code();
}

} // namespace

TEST_CASE("options set only the switches they name", "[recipe]") {
    const std::vector<std::string> options = {"!strip", "check", "!autodeps"};
    const auto overrides = read_options(options);
    REQUIRE(overrides);
    CHECK(overrides->strip == false);
    CHECK(overrides->check == true);
    CHECK(overrides->autodeps == false);
    CHECK_FALSE(overrides->docs);
    CHECK_FALSE(overrides->staticlibs);
}

TEST_CASE("unknown or repeated options are errors (D121)", "[recipe]") {
    CHECK(error_of({"lto"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"!"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"!!strip"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"strip", "!strip"}) == ErrorCode::RecipeDuplicateValue);
    CHECK(error_of({"docs", "docs"}) == ErrorCode::RecipeDuplicateValue);
}
