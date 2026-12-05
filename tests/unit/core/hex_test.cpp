// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/hex.hpp"

#include <array>
#include <string>

#include <catch2/catch_test_macros.hpp>

using kpb::core::sha256_from_hex;
using kpb::core::to_lowercase_hex;

namespace {

std::string sample_hex() {
    return "9f2c" + std::string(56, '0') + "00ab";
}

} // namespace

TEST_CASE("bytes are written as lowercase hexadecimal", "[core]") {
    constexpr std::array<std::uint8_t, 3> bytes = {0x00, 0xAB, 0x7F};
    CHECK(to_lowercase_hex(bytes) == "00ab7f");
}

TEST_CASE("a SHA-256 hash reads back from its hexadecimal form", "[core]") {
    kpb::core::Sha256Digest expected{};
    expected.front() = 0x9F;
    expected.at(1) = 0x2C;
    expected.back() = 0xAB;

    CHECK(sha256_from_hex(sample_hex()) == expected);
    CHECK(to_lowercase_hex(expected) == sample_hex());
}

TEST_CASE("only 64 lowercase hexadecimal digits are a SHA-256 hash", "[core]") {
    CHECK_FALSE(sha256_from_hex(""));
    CHECK_FALSE(sha256_from_hex(sample_hex().substr(1)));
    CHECK_FALSE(sha256_from_hex(sample_hex() + "0"));
    CHECK_FALSE(sha256_from_hex("9F2C" + sample_hex().substr(4)));
    CHECK_FALSE(sha256_from_hex("xx" + sample_hex().substr(2)));
}
