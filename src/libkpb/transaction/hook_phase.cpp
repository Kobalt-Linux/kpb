// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/hook_phase.hpp"

#include <algorithm>

#include "db/package_store.hpp"
#include "hooks/hook_matching.hpp"

namespace kpb::transaction {

namespace {

void append(std::vector<core::Warning>& to, std::vector<core::Warning>& from) {
    std::ranges::move(from, std::back_inserter(to));
}

} // namespace

std::vector<FiredHook> fired_hooks(std::span<const hooks::Hook> loaded, hooks::HookTiming timing,
                                   std::span<const hooks::PackageChange> changes) {
    std::vector<FiredHook> fired;
    for (const hooks::Hook& hook : loaded) {
        if (hook.timing != timing) {
            continue;
        }
        if (auto targets = hooks::match_hook(hook, changes)) {
            fired.push_back({.hook = hook, .targets = std::move(*targets)});
        }
    }
    return fired;
}

hooks::HookListener hook_listener(const TransactionEvents& events) {
    if (!events.hook_started) {
        return {};
    }
    return [&events](const hooks::Hook& hook) {
        events.hook_started(hook.name, hook.description.value_or(""));
    };
}

core::Expected<std::vector<core::Warning>>
run_pre_transaction_hooks(std::span<const FiredHook> fired, const hooks::HookRunContext& context) {
    std::vector<core::Warning> warnings;
    for (const FiredHook& entry : fired) {
        auto result = hooks::run_hook(entry.hook, entry.targets, context);
        if (!result) {
            return std::unexpected(result.error());
        }
        append(warnings, result->warnings);
    }
    return warnings;
}

core::Expected<std::vector<core::Warning>>
run_post_transaction_hooks(std::span<const FiredHook> fired, const hooks::HookRunContext& context,
                           const HookRecord& record) {
    std::vector<core::Warning> warnings;
    for (const FiredHook& entry : fired) {
        auto result = hooks::run_hook(entry.hook, entry.targets, context);
        // Only a PreTransaction hook can return an error, so this is a warning case.
        const bool failed = !result || result->outcome == hooks::HookOutcome::Failed;
        if (result) {
            append(warnings, result->warnings);
        }
        const auto status = failed ? db::HookStatus::Failed : db::HookStatus::Done;
        if (auto saved = record.log.set_hook_status(record.transaction_id, entry.hook.name, status);
            !saved) {
            return std::unexpected(saved.error());
        }
    }
    return warnings;
}

core::Expected<std::vector<std::string>> installed_package_names(db::Database& database) {
    db::PackageStore store(database);
    auto summaries = store.list();
    if (!summaries) {
        return std::unexpected(summaries.error());
    }
    std::vector<std::string> names;
    names.reserve(summaries->size());
    for (const db::PackageSummary& summary : *summaries) {
        names.push_back(summary.name);
    }
    return names;
}

std::vector<std::string> hook_names(std::span<const FiredHook> fired) {
    std::vector<std::string> names;
    names.reserve(fired.size());
    for (const FiredHook& entry : fired) {
        names.push_back(entry.hook.name);
    }
    return names;
}

} // namespace kpb::transaction
