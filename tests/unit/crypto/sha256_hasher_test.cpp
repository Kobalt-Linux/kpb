// SPDX-License-Identifier: GPL-3.0-or-later
#include "crypto/sha256_hasher.hpp"

#include <span>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "core/hex.hpp"

using kpb::crypto::sha256_of;
using kpb::crypto::Sha256Hasher;

namespace {

std::span<const std::uint8_t> bytes_of(std::string_view text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

std::string hex_of(std::string_view text) {
    return kpb::core::to_lowercase_hex(sha256_of(bytes_of(text)).value());
}

} // namespace

TEST_CASE("SHA-256 matches the standard test vectors", "[crypto]") {
    CHECK(hex_of("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(hex_of("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

TEST_CASE("hashing in pieces gives the same result as hashing at once", "[crypto]") {
    auto hasher = Sha256Hasher::create().value();
    REQUIRE(hasher.update(bytes_of("a")));
    REQUIRE(hasher.update(bytes_of("")));
    REQUIRE(hasher.update(bytes_of("bc")));
    CHECK(hasher.finish().value() == sha256_of(bytes_of("abc")).value());
}
