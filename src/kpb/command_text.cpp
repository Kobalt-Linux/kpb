// SPDX-License-Identifier: GPL-3.0-or-later
#include "command_text.hpp"

#include <algorithm>

namespace kpb::cli {

namespace {

bool is_safe(char character) noexcept {
    constexpr std::string_view safe_punctuation = "_@%+=:,./-";
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9') || safe_punctuation.contains(character);
}

} // namespace

std::string shell_quoted(std::string_view argument) {
    if (!argument.empty() && std::ranges::all_of(argument, is_safe)) {
        return std::string(argument);
    }
    std::string quoted = "'";
    for (const char character : argument) {
        if (character == '\'') {
            quoted += "'\\''";
        } else {
            quoted += character;
        }
    }
    return quoted + "'";
}

std::string command_text(std::span<const std::string> arguments) {
    std::string text;
    for (const std::string& argument : arguments) {
        if (!text.empty()) {
            text += ' ';
        }
        text += shell_quoted(argument);
    }
    return text;
}

} // namespace kpb::cli
