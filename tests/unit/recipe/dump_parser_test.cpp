// SPDX-License-Identifier: GPL-3.0-or-later
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "recipe/dump_parser.hpp"

using kpb::core::ErrorCode;
using kpb::recipe::parse_recipe_dump;

namespace {

std::string items(std::initializer_list<std::string_view> values) {
    std::string text;
    for (const std::string_view value : values) {
        text += value;
        text += '\0';
    }
    return text;
}

bool is_invalid(const std::string& output) {
    const auto dump = parse_recipe_dump(output);
    return !dump && dump.error().code() == ErrorCode::RecipeInvalidDump;
}

} // namespace

TEST_CASE("strings, arrays and functions are read from the dump (D119)", "[recipe]") {
    const auto dump = parse_recipe_dump(items({"pkgname", "-", "zlib", "depends", "2", "glibc",
                                               "a b", "noextract", "0", "functions", "2", "build",
                                               "package"}));
    REQUIRE(dump);
    CHECK_FALSE(dump->variables.at("pkgname").is_array);
    CHECK(dump->variables.at("pkgname").values == std::vector<std::string>{"zlib"});
    CHECK(dump->variables.at("depends").is_array);
    CHECK(dump->variables.at("depends").values == std::vector<std::string>{"glibc", "a b"});
    CHECK(dump->variables.at("noextract").values.empty());
    CHECK(dump->functions == std::set<std::string, std::less<>>{"build", "package"});
}

TEST_CASE("an empty string value is kept", "[recipe]") {
    const auto dump = parse_recipe_dump(items({"url", "-", "", "functions", "0"}));
    REQUIRE(dump);
    CHECK(dump->variables.at("url").values == std::vector<std::string>{""});
}

TEST_CASE("a malformed dump is refused", "[recipe]") {
    CHECK(is_invalid(""));
    CHECK(is_invalid(items({"pkgname", "-", "zlib"})));
    CHECK(is_invalid(items({"depends", "3", "a", "b", "functions", "0"})));
    CHECK(is_invalid(items({"depends", "x", "functions", "0"})));
    CHECK(is_invalid(items({"pkgname", "-", "a", "pkgname", "-", "b", "functions", "0"})));
    CHECK(is_invalid(items({"functions", "0", "functions", "0"})));
    CHECK(is_invalid(items({"functions", "-", "package"})));
    CHECK(is_invalid(items({"functions", "0"}) + "trailing"));
}
