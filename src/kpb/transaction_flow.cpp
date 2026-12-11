// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction_flow.hpp"

#include <algorithm>
#include <format>
#include <string>

#include "i18n/translation.hpp"
#include "transaction_summary.hpp"

namespace kpb::cli {

transaction::TransactionEvents terminal_transaction_events() {
    return {.hook_started = [](std::string_view hook, std::string_view description) {
        const std::string shown(description.empty() ? hook : description);
        print_message(i18n::fill(i18n::tr("==> {0}"), {{shown}}));
    }};
}

namespace {

/// "hello  /usr/bin/ping  setuid root, capabilities cap_net_raw+ep"
std::string privilege_line(const transaction::PrivilegedFile& file) {
    std::vector<std::string> parts;
    if (file.setuid_owner) {
        parts.push_back(i18n::fill(i18n::tr("setuid {0}"), {{*file.setuid_owner}}));
    }
    if (file.setgid_group) {
        parts.push_back(i18n::fill(i18n::tr("setgid {0}"), {{*file.setgid_group}}));
    }
    if (file.caps) {
        parts.push_back(i18n::fill(i18n::tr("capabilities {0}"), {{*file.caps}}));
    }
    std::string joined;
    for (const std::string& part : parts) {
        joined += joined.empty() ? part : ", " + part;
    }
    return std::format("  {}  /{}  {}", file.package, file.path, joined);
}

void show_privileged(std::span<const transaction::PrivilegedFile> files) {
    if (files.empty()) {
        return;
    }
    const std::string count = std::to_string(files.size());
    print_message(i18n::fill(i18n::tr("Files with special privileges ({0}):"), {{count}}));
    for (const transaction::PrivilegedFile& file : files) {
        print_message(privilege_line(file));
    }
}

} // namespace

std::optional<ExitStatus> review_plan(const PlanView& plan,
                                      const ConfirmationRequest& confirmation) {
    print_warnings(plan.warnings);
    if (!plan.problems.empty()) {
        for (const core::Error& problem : plan.problems) {
            print_error(problem);
        }
        return ExitStatus::Refused;
    }
    const std::string count = std::to_string(plan.items.size());
    print_message(i18n::fill(i18n::tr("Packages ({0}):"), {{count}}));
    for (const std::string& line : summary_lines(plan.items)) {
        print_message(line);
    }
    show_privileged(plan.privileged);
    if (confirmation.break_deps) {
        print_message(i18n::tr("Dependency checks are off (--break-deps)."));
    }
    switch (confirm(confirmation)) {
    case Confirmation::Accepted:
        return std::nullopt;
    case Confirmation::Declined:
        print_message(i18n::tr("Cancelled."));
        return ExitStatus::Failure;
    case Confirmation::NeedsYes:
        print_error(confirmation.break_deps
                        ? i18n::tr("--break-deps must be confirmed on a terminal")
                        : i18n::tr("no terminal to confirm on; use --yes"));
        return ExitStatus::Failure;
    }
    return ExitStatus::Failure;
}

ExitStatus report_result(const core::Expected<transaction::TransactionResult>& result,
                         std::size_t already_shown) {
    if (!result) {
        // Confirmed and started: 4 would say the plan was refused and nothing
        // ran (D154), so whatever stops the execution is 1 (D201).
        print_error(result.error());
        return ExitStatus::Failure;
    }
    const std::span<const core::Warning> warnings = result->warnings;
    print_warnings(warnings.subspan(std::min(already_shown, warnings.size())));
    return ExitStatus::Success;
}

} // namespace kpb::cli
