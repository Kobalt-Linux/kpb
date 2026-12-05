// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/option_list.hpp"

#include <array>
#include <optional>
#include <string_view>

#include "recipe/recipe_errors.hpp"

namespace kpb::recipe {

namespace {

constexpr std::string_view variable = "options";
constexpr char negation = '!';

struct Switch {
    std::string_view name;
    std::optional<bool> OptionOverrides::* member;
};

constexpr std::array<Switch, 5> switches = {{
    {.name = "strip", .member = &OptionOverrides::strip},
    {.name = "check", .member = &OptionOverrides::check},
    {.name = "docs", .member = &OptionOverrides::docs},
    {.name = "staticlibs", .member = &OptionOverrides::staticlibs},
    {.name = "autodeps", .member = &OptionOverrides::autodeps},
}};

const Switch* find_switch(std::string_view name) noexcept {
    for (const Switch& candidate : switches) {
        if (candidate.name == name) {
            return &candidate;
        }
    }
    return nullptr;
}

} // namespace

core::Expected<OptionOverrides> read_options(std::span<const std::string> options) {
    OptionOverrides overrides;
    for (const std::string& option : options) {
        std::string_view name = option;
        const bool enabled = !name.starts_with(negation);
        if (!enabled) {
            name.remove_prefix(1);
        }

        const Switch* found = find_switch(name);
        if (found == nullptr) {
            return invalid_value(variable, option);
        }
        std::optional<bool>& value = overrides.*found->member;
        if (value) {
            return duplicate_value(variable, name);
        }
        value = enabled;
    }
    return overrides;
}

} // namespace kpb::recipe
