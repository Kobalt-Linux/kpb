// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/utf8.hpp"

#include <catch2/catch_test_macros.hpp>

using kpb::core::has_control_character;
using kpb::core::is_valid_utf8;

TEST_CASE("well-formed UTF-8 is accepted", "[core]") {
    CHECK(is_valid_utf8(""));
    CHECK(is_valid_utf8("usr/lib/libz.so"));
    CHECK(is_valid_utf8("Biblioteca de compressão"));
    CHECK(is_valid_utf8("\xE2\x82\xAC"));     // U+20AC, three bytes
    CHECK(is_valid_utf8("\xF0\x9F\x93\xA6")); // U+1F4E6, four bytes
    CHECK(is_valid_utf8("\xF4\x8F\xBF\xBF")); // U+10FFFF, the last code point
}

TEST_CASE("malformed UTF-8 is rejected", "[core]") {
    CHECK_FALSE(is_valid_utf8("\x80"));             // lone continuation byte
    CHECK_FALSE(is_valid_utf8("\xC3"));             // truncated sequence
    CHECK_FALSE(is_valid_utf8("\xC0\xAF"));         // overlong form of '/'
    CHECK_FALSE(is_valid_utf8("\xE0\x80\xAF"));     // overlong three-byte form
    CHECK_FALSE(is_valid_utf8("\xED\xA0\x80"));     // surrogate U+D800
    CHECK_FALSE(is_valid_utf8("\xF4\x90\x80\x80")); // above U+10FFFF
    CHECK_FALSE(is_valid_utf8("\xFF"));
}

TEST_CASE("control characters are detected", "[core]") {
    CHECK(has_control_character("a\tb"));
    CHECK(has_control_character("a\nb"));
    CHECK(has_control_character("a\rb"));
    CHECK(has_control_character("a\x7F"));
    CHECK_FALSE(has_control_character("plain text"));
}
