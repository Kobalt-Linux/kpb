// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/pkgver_rules.hpp"

#include "core/ascii.hpp"

namespace kpb::version {

bool is_pkgver_separator(char character) noexcept {
    return character == '.' || character == '_';
}

bool is_valid_pkgver(std::string_view text) noexcept {
    if (text.empty()) {
        return false;
    }
    if (!core::is_ascii_alnum(text.front()) || !core::is_ascii_alnum(text.back())) {
        return false;
    }

    bool previous_was_separator = false;
    for (const char character : text) {
        if (core::is_ascii_alnum(character)) {
            previous_was_separator = false;
            continue;
        }
        if (!is_pkgver_separator(character) || previous_was_separator) {
            return false;
        }
        previous_was_separator = true;
    }
    return true;
}

} // namespace kpb::version
