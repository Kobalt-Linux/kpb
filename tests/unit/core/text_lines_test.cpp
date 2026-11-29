// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/text_lines.hpp"

#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::core::split_lines;
using Lines = std::vector<std::string_view>;

TEST_CASE("text is split at line breaks", "[core]") {
    CHECK(split_lines("a\nb\nc") == Lines{"a", "b", "c"});
}

TEST_CASE("a final line break is optional", "[core]") {
    CHECK(split_lines("a\nb\n") == Lines{"a", "b"});
    CHECK(split_lines("a\nb") == Lines{"a", "b"});
}

TEST_CASE("empty lines in the middle are kept for the caller to judge", "[core]") {
    CHECK(split_lines("a\n\nb") == Lines{"a", "", "b"});
}

TEST_CASE("empty text has no lines", "[core]") {
    CHECK(split_lines("").empty());
    CHECK(split_lines("\n") == Lines{});
}
