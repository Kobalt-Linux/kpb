// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/history_command.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

#include "db/transaction_log.hpp"
#include "i18n/translation.hpp"
#include "installed_database.hpp"
#include "package_display.hpp"
#include "terminal.hpp"
#include "transaction_summary.hpp"

namespace kpb::cli {

namespace {

std::string status_name(db::TransactionStatus status) {
    switch (status) {
    case db::TransactionStatus::Running:
        return i18n::tr("running");
    case db::TransactionStatus::Done:
        return i18n::tr("done");
    case db::TransactionStatus::Failed:
        return i18n::tr("failed");
    }
    return {};
}

/// The distinct actions of a transaction, in the order they first appear.
std::string actions_of(const db::TransactionEntry& entry) {
    std::vector<db::TransactionAction> actions;
    for (const db::TransactionItem& item : entry.items) {
        if (!std::ranges::contains(actions, item.action)) {
            actions.push_back(item.action);
        }
    }
    std::string text;
    for (const db::TransactionAction action : actions) {
        text += (text.empty() ? "" : ",") + action_name(action);
    }
    return text;
}

} // namespace

ExitStatus run_history(const Invocation& invocation) {
    auto database = open_installed_database(invocation.global.root);
    if (!database) {
        print_error(database.error());
        return exit_status_for(database.error());
    }
    if (!*database) {
        return ExitStatus::Success;
    }
    db::TransactionLog log(**database);
    const auto entries = log.history();
    if (!entries) {
        print_error(entries.error());
        return exit_status_for(entries.error());
    }
    for (const db::TransactionEntry& entry : *entries) {
        print_result(std::format("{}  {}  {}  {}  {}", entry.id, time_text(entry.started_at),
                                 actions_of(entry), status_name(entry.status), entry.command));
    }
    return ExitStatus::Success;
}

} // namespace kpb::cli
