// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/remove_command.hpp"

#include <utility>

#include "transaction/remove_transaction.hpp"
#include "transaction_flow.hpp"

namespace kpb::cli {

ExitStatus run_remove(const Invocation& invocation) {
    transaction::RemoveOptions options;
    options.root = invocation.global.root;
    options.names = invocation.arguments;
    options.break_deps = invocation.has("--break-deps");
    options.command = invocation.command_text;
    options.events = terminal_transaction_events();
    const ConfirmationRequest confirmation{.assume_yes = invocation.global.yes,
                                           .break_deps = options.break_deps};
    return run_transaction(transaction::RemoveTransaction::plan(std::move(options)), confirmation);
}

} // namespace kpb::cli
