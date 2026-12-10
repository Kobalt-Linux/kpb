// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "db/database.hpp"
#include "db/transaction_log.hpp"
#include "hooks/hook.hpp"
#include "hooks/hook_runner.hpp"
#include "hooks/package_change.hpp"
#include "transaction/transaction_events.hpp"

namespace kpb::transaction {

/// A hook that fires in a transaction, with its targets.
struct FiredHook {
    hooks::Hook hook;
    std::vector<std::string> targets;
};

/// Passes the hooks that start running on to the frontend (D177).
[[nodiscard]] hooks::HookListener hook_listener(const TransactionEvents& events);

/// The hooks of one timing that fire for these changes, in file name order.
[[nodiscard]] std::vector<FiredHook> fired_hooks(std::span<const hooks::Hook> loaded,
                                                 hooks::HookTiming timing,
                                                 std::span<const hooks::PackageChange> changes);

/// Runs the PreTransaction hooks (step 8). A hook with AbortOnFail that fails
/// stops the transaction; other failures are warnings (D56).
[[nodiscard]] core::Expected<std::vector<core::Warning>>
run_pre_transaction_hooks(std::span<const FiredHook> fired, const hooks::HookRunContext& context);

/// Where PostTransaction hooks record how they ended (D30).
struct HookRecord {
    db::TransactionLog& log;
    std::int64_t transaction_id;
};

/// Runs the PostTransaction hooks (step 12), already recorded as pending, and
/// marks each one done or failed. Failures are warnings (D17).
[[nodiscard]] core::Expected<std::vector<core::Warning>>
run_post_transaction_hooks(std::span<const FiredHook> fired, const hooks::HookRunContext& context,
                           const HookRecord& record);

/// Names of the installed packages, which hooks check their Depends against (D103).
[[nodiscard]] core::Expected<std::vector<std::string>>
installed_package_names(db::Database& database);

/// Names of the hooks, as recorded in transaction_hooks.
[[nodiscard]] std::vector<std::string> hook_names(std::span<const FiredHook> fired);

} // namespace kpb::transaction
