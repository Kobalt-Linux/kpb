// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/name_rules.hpp"

#include <algorithm>

#include "core/ascii.hpp"

namespace kpb::version {

namespace {

bool is_lowercase_or_digit(char character) noexcept {
    return core::is_ascii_digit(character) || (character >= 'a' && character <= 'z');
}

bool is_package_name_character(char character) noexcept {
    return is_lowercase_or_digit(character) || character == '.' || character == '_' ||
           character == '-';
}

bool is_soname_character(char character) noexcept {
    return core::is_ascii_alnum(character) || character == '.' || character == '_' ||
           character == '+' || character == '-';
}

} // namespace

bool is_valid_package_name(std::string_view name) noexcept {
    return !name.empty() && is_lowercase_or_digit(name.front()) &&
           std::ranges::all_of(name, is_package_name_character);
}

bool is_valid_relation_name(std::string_view name) noexcept {
    if (name.starts_with(shared_object_prefix)) {
        const std::string_view soname = name.substr(shared_object_prefix.size());
        return !soname.empty() && std::ranges::all_of(soname, is_soname_character);
    }
    return is_valid_package_name(name);
}

} // namespace kpb::version
