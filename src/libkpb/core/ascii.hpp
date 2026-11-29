// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace kpb::core {

// Locale-independent character classes. The <cctype> functions depend on the
// current locale, which must never change how versions or names are read.

constexpr bool is_ascii_digit(char character) noexcept {
    return character >= '0' && character <= '9';
}

constexpr bool is_ascii_alpha(char character) noexcept {
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

constexpr bool is_ascii_alnum(char character) noexcept {
    return is_ascii_digit(character) || is_ascii_alpha(character);
}

} // namespace kpb::core
