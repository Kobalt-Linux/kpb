// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/account_name.hpp"

#include <algorithm>

#include "core/ascii.hpp"

namespace kpb::core {

namespace {

bool is_lowercase_letter(char character) noexcept {
    return character >= 'a' && character <= 'z';
}

} // namespace

bool is_valid_account_name(std::string_view name) noexcept {
    if (name.empty() || (!is_lowercase_letter(name.front()) && name.front() != '_')) {
        return false;
    }
    return std::ranges::all_of(name, [](char character) {
        return is_lowercase_letter(character) || is_ascii_digit(character) || character == '_' ||
               character == '-';
    });
}

} // namespace kpb::core
