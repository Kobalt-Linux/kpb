// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "hooks/hook_timing.hpp"
#include "hooks/hook_trigger.hpp"

namespace kpb::hooks {

/// A valid .hook file (docs/spec/hooks.md, D100).
struct Hook {
    std::string name; ///< File name, such as "30-ldconfig.hook"; it orders hooks.
    std::vector<HookTrigger> triggers;
    std::optional<std::string> description;
    HookTiming timing = HookTiming::PostTransaction;
    std::vector<std::string> command; ///< Exec, split into arguments (D101).
    std::vector<std::string> depends;
    bool abort_on_fail = false; ///< PreTransaction only.
    bool needs_targets = false;
};

} // namespace kpb::hooks
