// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/command_line.hpp"

namespace kpb::hooks {

namespace {

bool is_blank(char character) noexcept {
    return character == ' ' || character == '\t';
}

} // namespace

std::optional<std::vector<std::string>> split_command_line(std::string_view line) {
    std::vector<std::string> arguments;
    std::string current;
    bool in_argument = false;
    char quote = 0;

    for (const char character : line) {
        if (quote != 0) {
            if (character == quote) {
                quote = 0;
            } else {
                current += character;
            }
            continue;
        }
        if (character == '"' || character == '\'') {
            quote = character;
            in_argument = true;
        } else if (is_blank(character)) {
            if (in_argument) {
                arguments.push_back(std::move(current));
                current.clear();
                in_argument = false;
            }
        } else {
            current += character;
            in_argument = true;
        }
    }

    if (quote != 0) {
        return std::nullopt;
    }
    if (in_argument) {
        arguments.push_back(std::move(current));
    }
    return arguments;
}

} // namespace kpb::hooks
