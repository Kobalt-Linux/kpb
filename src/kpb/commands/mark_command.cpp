// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/mark_command.hpp"

#include "terminal.hpp"
#include "transaction/mark_transaction.hpp"

namespace kpb::cli {

ExitStatus run_mark(const Invocation& invocation) {
    const auto marked = transaction::mark_packages({.root = invocation.global.root,
                                                    .names = invocation.arguments,
                                                    .reason = invocation.has("--deps")
                                                                  ? db::InstallReason::Dependency
                                                                  : db::InstallReason::Explicit,
                                                    .command = invocation.command_text});
    if (!marked) {
        print_error(marked.error());
        return exit_status_for(marked.error());
    }
    print_warnings(marked->warnings);
    return ExitStatus::Success;
}

} // namespace kpb::cli
