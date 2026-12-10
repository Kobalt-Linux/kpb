// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace kpb::cli {

/// The commands of the 1st milestone (D39, D147).
enum class CommandName : std::uint8_t {
    Build,
    Install,
    Remove,
    Query,
    Info,
    Files,
    Owns,
    History,
    Mark,
    Verify,
    Clean,
};

/// Options every command accepts (docs/arquitetura.md, section 4).
struct GlobalOptions {
    std::filesystem::path root = "/";
    std::optional<std::filesystem::path> config; ///< --config: another kpb.conf.
    bool yes = false;
};

/// A command to run, as the command line asked for it.
struct Invocation {
    CommandName command = CommandName::Query;
    GlobalOptions global;
    std::set<std::string, std::less<>> flags; ///< Command options given, as "--reinstall".
    std::vector<std::string> arguments;
    std::string command_text; ///< For the history (D160).

    [[nodiscard]] bool has(std::string_view flag) const { return flags.contains(flag); }
};

/// What the command line asks for.
struct ParsedCommandLine {
    enum class Request : std::uint8_t { Run, Help, Version };
    Request request = Request::Run;
    Invocation invocation; ///< Only for Run.
};

/// Reads `kpb [global options] <command> [options] [arguments]` (D151). Global
/// options may come before or after the command; options are long only
/// ("--root dir" or "--root=dir"), besides -h; "--" ends them. `arguments`
/// starts with the program name.
///
/// On a usage error, the result is a translated message (exit status 2).
[[nodiscard]] std::expected<ParsedCommandLine, std::string>
parse_command_line(std::span<const std::string> arguments);

} // namespace kpb::cli
