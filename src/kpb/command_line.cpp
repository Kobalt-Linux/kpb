// SPDX-License-Identifier: GPL-3.0-or-later
#include "command_line.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

#include "command_text.hpp"
#include "i18n/translation.hpp"

namespace kpb::cli {

namespace {

using UsageError = std::unexpected<std::string>;

/// What a command accepts.
struct CommandSpec {
    std::string_view name;
    CommandName command;
    std::span<const std::string_view> flags;
    std::size_t min_arguments;
    std::size_t max_arguments;
};

constexpr std::size_t many = 1'000'000;

constexpr std::array<std::string_view, 5> build_flags = {"--install", "--nocheck", "--keep",
                                                         "--clean", "--break-deps"};
constexpr std::array<std::string_view, 5> install_flags = {"--reinstall", "--downgrade", "--asdeps",
                                                           "--asexplicit", "--break-deps"};
constexpr std::array<std::string_view, 1> remove_flags = {"--break-deps"};
constexpr std::array<std::string_view, 3> query_flags = {"--explicit", "--deps", "--orphans"};
constexpr std::array<std::string_view, 2> mark_flags = {"--explicit", "--deps"};
constexpr std::array<std::string_view, 1> clean_flags = {"--all"};

constexpr std::array<CommandSpec, 11> commands = {{
    {.name = "build",
     .command = CommandName::Build,
     .flags = build_flags,
     .min_arguments = 0,
     .max_arguments = 1},
    {.name = "install",
     .command = CommandName::Install,
     .flags = install_flags,
     .min_arguments = 1,
     .max_arguments = many},
    {.name = "remove",
     .command = CommandName::Remove,
     .flags = remove_flags,
     .min_arguments = 1,
     .max_arguments = many},
    {.name = "query",
     .command = CommandName::Query,
     .flags = query_flags,
     .min_arguments = 0,
     .max_arguments = 1},
    {.name = "info",
     .command = CommandName::Info,
     .flags = {},
     .min_arguments = 1,
     .max_arguments = 1},
    {.name = "files",
     .command = CommandName::Files,
     .flags = {},
     .min_arguments = 1,
     .max_arguments = 1},
    {.name = "owns",
     .command = CommandName::Owns,
     .flags = {},
     .min_arguments = 1,
     .max_arguments = 1},
    {.name = "history",
     .command = CommandName::History,
     .flags = {},
     .min_arguments = 0,
     .max_arguments = 0},
    {.name = "mark",
     .command = CommandName::Mark,
     .flags = mark_flags,
     .min_arguments = 1,
     .max_arguments = many},
    {.name = "verify",
     .command = CommandName::Verify,
     .flags = {},
     .min_arguments = 0,
     .max_arguments = many},
    {.name = "clean",
     .command = CommandName::Clean,
     .flags = clean_flags,
     .min_arguments = 0,
     .max_arguments = 0},
}};

/// Options that contradict each other.
constexpr std::array<std::pair<std::string_view, std::string_view>, 5> exclusive_flags = {{
    {"--keep", "--clean"},
    {"--asdeps", "--asexplicit"},
    {"--explicit", "--deps"},
    {"--explicit", "--orphans"},
    {"--deps", "--orphans"},
}};

bool is_command_flag(std::string_view option) {
    return std::ranges::any_of(commands, [&](const CommandSpec& spec) {
        return std::ranges::contains(spec.flags, option);
    });
}

UsageError usage_error(const char* source, std::span<const std::string> params = {}) {
    return UsageError(i18n::fill(i18n::tr(source), params));
}

/// The pieces of the command line, before they are checked against the command.
struct Pieces {
    ParsedCommandLine parsed;
    std::optional<std::string> command_name;
    std::vector<std::string> options; ///< Command options, in order.
};

/// Reads the value of an option that takes one: "--root=dir" or "--root dir".
std::expected<std::string, std::string> take_value(std::span<const std::string> arguments,
                                                   std::size_t& index, std::string_view name) {
    const std::string& argument = arguments[index];
    if (argument.size() > name.size() && argument[name.size()] == '=') {
        return argument.substr(name.size() + 1);
    }
    if (index + 1 >= arguments.size()) {
        return usage_error(i18n::marked("option {0} needs a value"), {{std::string(name)}});
    }
    return arguments[++index];
}

bool names_option(std::string_view argument, std::string_view name) {
    return argument == name || (argument.starts_with(name) && argument.size() > name.size() &&
                                argument[name.size()] == '=');
}

/// Reads one argument that starts with "-"; false if it is not a global option.
std::expected<bool, std::string> read_global(std::span<const std::string> arguments,
                                             std::size_t& index, Pieces& pieces) {
    const std::string& argument = arguments[index];
    GlobalOptions& global = pieces.parsed.invocation.global;
    if (argument == "-h" || argument == "--help") {
        pieces.parsed.request = ParsedCommandLine::Request::Help;
    } else if (argument == "--version") {
        pieces.parsed.request = ParsedCommandLine::Request::Version;
    } else if (argument == "--yes") {
        global.yes = true;
    } else if (names_option(argument, "--root")) {
        auto value = take_value(arguments, index, "--root");
        if (!value) {
            return std::unexpected(value.error());
        }
        global.root = *value;
    } else if (names_option(argument, "--config")) {
        auto value = take_value(arguments, index, "--config");
        if (!value) {
            return std::unexpected(value.error());
        }
        global.config = *value;
    } else {
        return false;
    }
    return true;
}

/// Splits the command line into global options, the command, its options and
/// its arguments.
std::expected<Pieces, std::string> split(std::span<const std::string> arguments) {
    Pieces pieces;
    bool options_ended = false;
    for (std::size_t index = 1; index < arguments.size(); ++index) {
        const std::string& argument = arguments[index];
        const bool is_option = !options_ended && argument.size() > 1 && argument.starts_with('-');
        if (!is_option) {
            if (argument == "--" && !options_ended) {
                options_ended = true;
            } else if (!pieces.command_name) {
                pieces.command_name = argument;
            } else {
                pieces.parsed.invocation.arguments.push_back(argument);
            }
            continue;
        }
        if (argument == "--") {
            options_ended = true;
            continue;
        }
        auto global = read_global(arguments, index, pieces);
        if (!global) {
            return std::unexpected(global.error());
        }
        if (*global) {
            continue;
        }
        if (!is_command_flag(argument)) {
            return usage_error(i18n::marked("unknown option {0}"), {{argument}});
        }
        pieces.options.push_back(argument);
    }
    return pieces;
}

const CommandSpec* find_command(std::string_view name) {
    const auto* found = std::ranges::find(commands, name, &CommandSpec::name);
    return found == commands.end() ? nullptr : found;
}

/// Options that cannot go together, or that need another (D151, D157).
std::expected<void, std::string> check_combinations(const Invocation& invocation) {
    const auto both = [&](std::string_view first, std::string_view second) {
        return invocation.has(first) && invocation.has(second);
    };
    const auto together = [](std::string_view first, std::string_view second) {
        return usage_error(i18n::marked("{0} and {1} cannot be used together"),
                           {{std::string(first), std::string(second)}});
    };
    for (const auto& [first, second] : exclusive_flags) {
        if (both(first, second)) {
            return together(first, second);
        }
    }
    switch (invocation.command) {
    case CommandName::Build:
        if (invocation.has("--break-deps") && !invocation.has("--install")) {
            return usage_error(i18n::marked("--break-deps needs --install"));
        }
        break;
    case CommandName::Query:
        if (!invocation.arguments.empty() && !invocation.flags.empty()) {
            return usage_error(i18n::marked("query filters cannot be used with a package name"));
        }
        break;
    case CommandName::Mark:
        if (invocation.flags.empty()) {
            return usage_error(i18n::marked("mark needs --explicit or --deps"));
        }
        break;
    default:
        break;
    }
    return {};
}

std::expected<void, std::string> check_command(const CommandSpec& spec, Pieces& pieces) {
    Invocation& invocation = pieces.parsed.invocation;
    invocation.command = spec.command;
    for (const std::string& option : pieces.options) {
        if (!std::ranges::contains(spec.flags, option)) {
            return usage_error(i18n::marked("option {0} does not apply to {1}"),
                               {{option, std::string(spec.name)}});
        }
        invocation.flags.insert(option);
    }
    const std::size_t count = invocation.arguments.size();
    if (count < spec.min_arguments) {
        return usage_error(i18n::marked("{0}: missing argument"), {{std::string(spec.name)}});
    }
    if (count > spec.max_arguments) {
        return usage_error(i18n::marked("{0}: too many arguments"), {{std::string(spec.name)}});
    }
    return check_combinations(invocation);
}

} // namespace

std::expected<ParsedCommandLine, std::string>
parse_command_line(std::span<const std::string> arguments) {
    auto pieces = split(arguments);
    if (!pieces) {
        return std::unexpected(pieces.error());
    }
    if (pieces->parsed.request != ParsedCommandLine::Request::Run) {
        return pieces->parsed;
    }
    if (!pieces->command_name) {
        return usage_error(i18n::marked("no command given"));
    }
    const CommandSpec* spec = find_command(*pieces->command_name);
    if (spec == nullptr) {
        return usage_error(i18n::marked("unknown command {0}"), {{*pieces->command_name}});
    }
    if (auto checked = check_command(*spec, *pieces); !checked) {
        return std::unexpected(checked.error());
    }
    pieces->parsed.invocation.command_text = command_text(arguments);
    return pieces->parsed;
}

} // namespace kpb::cli
