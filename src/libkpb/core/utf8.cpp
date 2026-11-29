// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/utf8.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace kpb::core {

namespace {

bool is_continuation_byte(std::uint8_t byte) noexcept {
    return (byte & 0xC0U) == 0x80U;
}

/// Length of the sequence started by `lead`, or 0 if it cannot start one.
std::size_t sequence_length(std::uint8_t lead) noexcept {
    if (lead < 0x80U) {
        return 1;
    }
    if (lead >= 0xC2U && lead <= 0xDFU) {
        return 2;
    }
    if (lead >= 0xE0U && lead <= 0xEFU) {
        return 3;
    }
    if (lead >= 0xF0U && lead <= 0xF4U) {
        return 4;
    }
    return 0; // continuation byte, overlong lead (C0, C1) or beyond U+10FFFF
}

/// Rejects a multi-byte sequence whose second byte makes an overlong form, a
/// surrogate (U+D800 to U+DFFF) or a code point above U+10FFFF.
bool second_byte_is_allowed(std::string_view sequence) noexcept {
    const auto second = static_cast<std::uint8_t>(sequence[1]);
    switch (static_cast<std::uint8_t>(sequence[0])) {
    case 0xE0U:
        return second >= 0xA0U;
    case 0xEDU:
        return second <= 0x9FU;
    case 0xF0U:
        return second >= 0x90U;
    case 0xF4U:
        return second <= 0x8FU;
    default:
        return true;
    }
}

} // namespace

bool is_valid_utf8(std::string_view text) noexcept {
    std::size_t position = 0;
    while (position < text.size()) {
        const auto lead = static_cast<std::uint8_t>(text[position]);
        const std::size_t length = sequence_length(lead);
        if (length == 0 || position + length > text.size()) {
            return false;
        }
        for (std::size_t offset = 1; offset < length; ++offset) {
            if (!is_continuation_byte(static_cast<std::uint8_t>(text[position + offset]))) {
                return false;
            }
        }
        if (length > 1 && !second_byte_is_allowed(text.substr(position, length))) {
            return false;
        }
        position += length;
    }
    return true;
}

bool has_control_character(std::string_view text) noexcept {
    return std::ranges::any_of(text, [](char character) {
        const auto code = static_cast<std::uint8_t>(character);
        return code < 0x20U || code == 0x7FU;
    });
}

} // namespace kpb::core
