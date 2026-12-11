// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <span>
#include <vector>

#include "core/error.hpp"
#include "core/expected.hpp"
#include "core/warning.hpp"
#include "db/transaction_item.hpp"
#include "exit_status.hpp"
#include "terminal.hpp"
#include "transaction/privileged_file.hpp"
#include "transaction/transaction_events.hpp"
#include "transaction/transaction_result.hpp"

namespace kpb::cli {

/// What a planned transaction shows before it may run.
struct PlanView {
    std::span<const db::TransactionItem> items;
    std::span<const core::Error> problems;
    std::span<const core::Warning> warnings;
    /// Files the packages bring with setuid, setgid or capabilities (D186).
    std::span<const transaction::PrivilegedFile> privileged;
};

/// The frontend side of the transaction events (D177): "==> <Description>"
/// on standard error when a hook starts, or the hook's file name without one.
[[nodiscard]] transaction::TransactionEvents terminal_transaction_events();

/// Shows the plan's warnings, problems and summary and asks for confirmation
/// (D152). Returns the exit status if the transaction must not run.
[[nodiscard]] std::optional<ExitStatus> review_plan(const PlanView& plan,
                                                    const ConfirmationRequest& confirmation);

/// Reports how an executed transaction ended. An error is always exit status 1,
/// even one that the plan would refuse with 4 (D201). `already_shown` warnings were
/// shown with the plan, and the result repeats them.
[[nodiscard]] ExitStatus report_result(const core::Expected<transaction::TransactionResult>& result,
                                       std::size_t already_shown);

/// Install or remove (docs/arquitetura.md, section 5): plan, review, execute.
template <typename Transaction>
[[nodiscard]] ExitStatus run_transaction(core::Expected<Transaction> planned,
                                         const ConfirmationRequest& confirmation) {
    if (!planned) {
        print_error(planned.error());
        return exit_status_for(planned.error());
    }
    std::vector<transaction::PrivilegedFile> privileged;
    if constexpr (requires { planned->privileged_files(); }) {
        privileged = planned->privileged_files();
    }
    const PlanView plan{.items = planned->items(),
                        .problems = planned->problems(),
                        .warnings = planned->warnings(),
                        .privileged = privileged};
    if (auto stop = review_plan(plan, confirmation)) {
        return *stop;
    }
    const std::size_t shown = plan.warnings.size();
    return report_result(planned->execute(), shown);
}

} // namespace kpb::cli
