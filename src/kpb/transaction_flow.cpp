// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction_flow.hpp"

#include <algorithm>
#include <string>

#include "i18n/translation.hpp"
#include "transaction_summary.hpp"

namespace kpb::cli {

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
        print_error(result.error());
        return exit_status_for(result.error());
    }
    const std::span<const core::Warning> warnings = result->warnings;
    print_warnings(warnings.subspan(std::min(already_shown, warnings.size())));
    return ExitStatus::Success;
}

} // namespace kpb::cli
