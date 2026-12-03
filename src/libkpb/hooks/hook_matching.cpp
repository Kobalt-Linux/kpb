// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_matching.hpp"

#include <algorithm>
#include <set>
#include <string_view>

#include <fnmatch.h>

namespace kpb::hooks {

namespace {

/// The last pattern that matches decides; a leading '!' excludes (D102).
bool targets_match(const std::vector<std::string>& patterns, const std::string& value) {
    bool matched = false;
    for (const std::string& pattern : patterns) {
        const bool excludes = pattern.starts_with('!');
        const std::string glob = excludes ? pattern.substr(1) : pattern;
        if (::fnmatch(glob.c_str(), value.c_str(), 0) == 0) {
            matched = !excludes;
        }
    }
    return matched;
}

void collect(const HookTrigger& trigger, const PackageChange& change,
             std::set<std::string>& targets) {
    if (std::ranges::find(trigger.operations, change.operation) == trigger.operations.end()) {
        return;
    }
    if (trigger.type == HookTriggerType::Package) {
        if (targets_match(trigger.targets, change.package)) {
            targets.insert(change.package);
        }
        return;
    }
    for (const std::string& path : change.paths) {
        if (targets_match(trigger.targets, path)) {
            targets.insert(path);
        }
    }
}

} // namespace

std::optional<std::vector<std::string>> match_hook(const Hook& hook,
                                                   std::span<const PackageChange> changes) {
    std::set<std::string> targets;
    for (const HookTrigger& trigger : hook.triggers) {
        for (const PackageChange& change : changes) {
            collect(trigger, change, targets);
        }
    }
    if (targets.empty()) {
        return std::nullopt;
    }
    return std::vector<std::string>(targets.begin(), targets.end());
}

} // namespace kpb::hooks
