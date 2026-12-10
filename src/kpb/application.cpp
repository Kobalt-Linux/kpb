// SPDX-License-Identifier: GPL-3.0-or-later
#include "application.hpp"

#include <format>

#include "command_line.hpp"
#include "commands/build_command.hpp"
#include "commands/clean_command.hpp"
#include "commands/files_command.hpp"
#include "commands/history_command.hpp"
#include "commands/info_command.hpp"
#include "commands/install_command.hpp"
#include "commands/mark_command.hpp"
#include "commands/owns_command.hpp"
#include "commands/query_command.hpp"
#include "commands/remove_command.hpp"
#include "commands/verify_command.hpp"
#include "exit_status.hpp"
#include "help_text.hpp"
#include "i18n/translation.hpp"
#include "install_paths.hpp"
#include "settings_loader.hpp"
#include "terminal.hpp"

namespace kpb::cli {

namespace {

ExitStatus dispatch(const Invocation& invocation) {
    switch (invocation.command) {
    case CommandName::Build:
        return run_build(invocation);
    case CommandName::Install:
        return run_install(invocation);
    case CommandName::Remove:
        return run_remove(invocation);
    case CommandName::Query:
        return run_query(invocation);
    case CommandName::Info:
        return run_info(invocation);
    case CommandName::Files:
        return run_files(invocation);
    case CommandName::Owns:
        return run_owns(invocation);
    case CommandName::History:
        return run_history(invocation);
    case CommandName::Mark:
        return run_mark(invocation);
    case CommandName::Verify:
        return run_verify(invocation);
    case CommandName::Clean:
        return run_clean(invocation);
    }
    return ExitStatus::Failure;
}

ExitStatus run(std::span<const std::string> arguments) {
    const auto parsed = parse_command_line(arguments);
    if (!parsed) {
        print_error(parsed.error());
        print_message(i18n::tr("Try 'kpb --help'."));
        return ExitStatus::Usage;
    }
    switch (parsed->request) {
    case ParsedCommandLine::Request::Help:
        print_result(help_text());
        return ExitStatus::Success;
    case ParsedCommandLine::Request::Version:
        print_result(std::format("kpb {}", kpb_version));
        return ExitStatus::Success;
    case ParsedCommandLine::Request::Run:
        break;
    }
    const Invocation& invocation = parsed->invocation;
    // kpb.conf is read by every command, so that a broken one is always reported.
    if (auto checked = check_general_config(
            {.system_directory = config_directory, .general_file = invocation.global.config});
        !checked) {
        print_error(checked.error());
        return exit_status_for(checked.error());
    }
    return dispatch(invocation);
}

} // namespace

int run_application(std::span<const std::string> arguments) {
    i18n::initialize(locale_directory);
    return static_cast<int>(run(arguments));
}

} // namespace kpb::cli
