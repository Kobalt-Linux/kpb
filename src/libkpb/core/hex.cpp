// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/hex.hpp"

#include <cstddef>

namespace kpb::core {

namespace {

constexpr std::string_view lowercase_digits = "0123456789abcdef";

std::optional<std::uint8_t> lowercase_digit_value(char digit) noexcept {
    if (digit >= '0' && digit <= '9') {
        return static_cast<std::uint8_t>(digit - '0');
    }
    if (digit >= 'a' && digit <= 'f') {
        return static_cast<std::uint8_t>(digit - 'a' + 10);
    }
    return std::nullopt;
}

} // namespace

std::string to_lowercase_hex(std::span<const std::uint8_t> bytes) {
    std::string text;
    text.reserve(bytes.size() * 2);
    for (const std::uint8_t byte : bytes) {
        text += lowercase_digits[byte >> 4U];
        text += lowercase_digits[byte & 0x0FU];
    }
    return text;
}

std::optional<Sha256Digest> sha256_from_hex(std::string_view text) noexcept {
    Sha256Digest digest{};
    if (text.size() != digest.size() * 2) {
        return std::nullopt;
    }
    for (std::size_t index = 0; index < digest.size(); ++index) {
        const auto high = lowercase_digit_value(text[index * 2]);
        const auto low = lowercase_digit_value(text[(index * 2) + 1]);
        if (!high || !low) {
            return std::nullopt;
        }
        digest.at(index) = static_cast<std::uint8_t>((static_cast<unsigned>(*high) << 4U) | *low);
    }
    return digest;
}

} // namespace kpb::core
