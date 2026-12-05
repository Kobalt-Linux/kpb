// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/attribute_list.hpp"

#include <optional>
#include <set>
#include <string_view>

#include "core/account_name.hpp"
#include "package/field_rules.hpp"
#include "recipe/recipe_errors.hpp"

namespace kpb::recipe {

namespace {

constexpr std::string_view variable = "attrs";
constexpr std::string_view blanks = " \t";
constexpr std::uint32_t largest_mode = 07777;

std::vector<std::string_view> words_of(std::string_view text) {
    std::vector<std::string_view> words;
    while (true) {
        const auto start = text.find_first_not_of(blanks);
        if (start == std::string_view::npos) {
            return words;
        }
        text.remove_prefix(start);
        const auto end = text.find_first_of(blanks);
        words.push_back(text.substr(0, end));
        if (end == std::string_view::npos) {
            return words;
        }
        text.remove_prefix(end);
    }
}

/// Octal digits only, up to 07777.
std::optional<std::uint32_t> parse_mode(std::string_view text) noexcept {
    if (text.empty() || text.size() > 4) {
        return std::nullopt;
    }
    std::uint32_t mode = 0;
    for (const char digit : text) {
        if (digit < '0' || digit > '7') {
            return std::nullopt;
        }
        mode = (mode * 8U) + static_cast<std::uint32_t>(digit - '0');
    }
    return mode <= largest_mode ? std::optional(mode) : std::nullopt;
}

/// Stores one key=value pair; false if the key is unknown, repeated or its value invalid.
bool store(package::PathAttributes& attributes, std::string_view key, std::string_view value) {
    if (key == "owner" && !attributes.owner && core::is_valid_account_name(value)) {
        attributes.owner = std::string(value);
        return true;
    }
    if (key == "group" && !attributes.group && core::is_valid_account_name(value)) {
        attributes.group = std::string(value);
        return true;
    }
    if (key == "mode" && !attributes.mode) {
        attributes.mode = parse_mode(value);
        return attributes.mode.has_value();
    }
    if (key == "caps" && !attributes.caps && package::is_valid_single_line_text(value)) {
        attributes.caps = std::string(value);
        return true;
    }
    return false;
}

std::optional<package::PathAttributes> parse_entry(std::string_view entry) {
    const auto words = words_of(entry);
    if (words.size() < 2 || !package::is_valid_package_path(words.front())) {
        return std::nullopt;
    }
    package::PathAttributes attributes;
    attributes.path = std::string(words.front());
    for (std::size_t index = 1; index < words.size(); ++index) {
        const std::string_view pair = words[index];
        const auto equals = pair.find('=');
        if (equals == std::string_view::npos ||
            !store(attributes, pair.substr(0, equals), pair.substr(equals + 1))) {
            return std::nullopt;
        }
    }
    return attributes;
}

} // namespace

core::Expected<std::vector<package::PathAttributes>>
read_attributes(std::span<const std::string> entries) {
    std::vector<package::PathAttributes> result;
    result.reserve(entries.size());
    std::set<std::string, std::less<>> paths;
    for (const std::string& entry : entries) {
        auto attributes = parse_entry(entry);
        if (!attributes) {
            return invalid_value(variable, entry);
        }
        if (!paths.insert(attributes->path).second) {
            return duplicate_value(variable, attributes->path);
        }
        result.push_back(std::move(*attributes));
    }
    return result;
}

} // namespace kpb::recipe
