// SPDX-License-Identifier: GPL-3.0-or-later
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "recipe/attribute_list.hpp"

using kpb::core::ErrorCode;
using kpb::recipe::read_attributes;

namespace {

ErrorCode error_of(const std::vector<std::string>& entries) {
    return read_attributes(entries).error().code();
}

} // namespace

TEST_CASE("the attrs example of the specification is read", "[recipe]") {
    const std::vector<std::string> entries = {
        "var/lib/postgres  owner=postgres group=postgres mode=0700",
        "usr/bin/sudo      mode=4755",
        "usr/bin/ping\tcaps=cap_net_raw+ep",
    };
    const auto attributes = read_attributes(entries);
    REQUIRE(attributes);
    REQUIRE(attributes->size() == 3);
    CHECK(attributes->at(0).path == "var/lib/postgres");
    CHECK(attributes->at(0).owner == "postgres");
    CHECK(attributes->at(0).group == "postgres");
    CHECK(attributes->at(0).mode == 0700U);
    CHECK_FALSE(attributes->at(0).caps);
    CHECK(attributes->at(1).mode == 04755U);
    CHECK(attributes->at(2).caps == "cap_net_raw+ep");
}

TEST_CASE("malformed attrs entries are errors", "[recipe]") {
    CHECK(error_of({"usr/bin/x"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"/usr/bin/x mode=0755"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"usr/bin/x color=red"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"usr/bin/x mode"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"usr/bin/x mode=0800"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"usr/bin/x mode=17777"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"usr/bin/x mode=0755 mode=0700"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"usr/bin/x owner=Root"}) == ErrorCode::RecipeInvalidValue);
    CHECK(error_of({"usr/bin/x caps="}) == ErrorCode::RecipeInvalidValue);
}

TEST_CASE("a path may appear in attrs only once (D93)", "[recipe]") {
    CHECK(error_of({"usr/bin/x mode=0755", "usr/bin/x owner=root"}) ==
          ErrorCode::RecipeDuplicateValue);
}
