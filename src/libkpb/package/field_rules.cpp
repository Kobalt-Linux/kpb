// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/field_rules.hpp"

#include <algorithm>

#include "core/ascii.hpp"
#include "core/utf8.hpp"

namespace kpb::package {

namespace {

bool is_lowercase_letter(char character) noexcept {
    return character >= 'a' && character <= 'z';
}

bool all_components_are_proper(std::string_view path) noexcept {
    std::size_t start = 0;
    while (start <= path.size()) {
        const std::size_t end = std::min(path.find('/', start), path.size());
        const std::string_view component = path.substr(start, end - start);
        if (component.empty() || component == "." || component == "..") {
            return false;
        }
        start = end + 1;
    }
    return true;
}

} // namespace

bool is_valid_package_path(std::string_view path) noexcept {
    return !path.empty() && core::is_valid_utf8(path) && !core::has_control_character(path) &&
           all_components_are_proper(path);
}

std::string_view parent_of(std::string_view path) noexcept {
    const std::size_t last_slash = path.rfind('/');
    return last_slash == std::string_view::npos ? std::string_view{} : path.substr(0, last_slash);
}

bool is_valid_account_name(std::string_view name) noexcept {
    if (name.empty() || (!is_lowercase_letter(name.front()) && name.front() != '_')) {
        return false;
    }
    return std::ranges::all_of(name, [](char character) {
        return is_lowercase_letter(character) || core::is_ascii_digit(character) ||
               character == '_' || character == '-';
    });
}

bool is_valid_arch(std::string_view arch) noexcept {
    return !arch.empty() && std::ranges::all_of(arch, [](char character) {
        return is_lowercase_letter(character) || core::is_ascii_digit(character) ||
               character == '_';
    });
}

bool is_valid_license_id(std::string_view license) noexcept {
    return !license.empty() && std::ranges::all_of(license, [](char character) {
        return core::is_ascii_alnum(character) || character == '.' || character == '+' ||
               character == '-';
    });
}

bool is_valid_single_line_text(std::string_view text) noexcept {
    return !text.empty() && core::is_valid_utf8(text) && !core::has_control_character(text);
}

} // namespace kpb::package
