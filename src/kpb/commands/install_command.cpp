// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/install_command.hpp"

#include <utility>

#include "i18n/translation.hpp"
#include "terminal.hpp"
#include "transaction/install_transaction.hpp"
#include "transaction_flow.hpp"

namespace kpb::cli {

namespace {

constexpr std::string_view package_suffix = ".kpkg.tar.zst";

/// A name means a repository package (D158), which the 1st milestone cannot install.
bool is_package_name(std::string_view argument) {
    return !argument.contains('/') && !argument.ends_with(package_suffix);
}

std::optional<db::InstallReason> requested_reason(const Invocation& invocation) {
    if (invocation.has("--asdeps")) {
        return db::InstallReason::Dependency;
    }
    if (invocation.has("--asexplicit")) {
        return db::InstallReason::Explicit;
    }
    return std::nullopt;
}

} // namespace

ExitStatus run_install(const Invocation& invocation) {
    for (const std::string& argument : invocation.arguments) {
        if (is_package_name(argument)) {
            print_error(i18n::fill(
                i18n::tr("{0}: installing by name needs repositories, which do not exist yet; "
                         "give a package file"),
                {{argument}}));
            return ExitStatus::Failure;
        }
    }
    transaction::InstallOptions options;
    options.root = invocation.global.root;
    options.files.assign(invocation.arguments.begin(), invocation.arguments.end());
    options.reason = requested_reason(invocation);
    options.reinstall = invocation.has("--reinstall");
    options.downgrade = invocation.has("--downgrade");
    options.break_deps = invocation.has("--break-deps");
    options.command = invocation.command_text;
    return install_files(std::move(options), invocation.global.yes);
}

ExitStatus install_files(transaction::InstallOptions options, bool assume_yes) {
    options.events = terminal_transaction_events();
    const ConfirmationRequest confirmation{.assume_yes = assume_yes,
                                           .break_deps = options.break_deps};
    return run_transaction(transaction::InstallTransaction::plan(std::move(options)), confirmation);
}

} // namespace kpb::cli
