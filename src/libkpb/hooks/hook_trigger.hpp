// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

#include "hooks/hook_operation.hpp"
#include "hooks/hook_trigger_type.hpp"

namespace kpb::hooks {

/// One [Trigger] section. Targets keep their order and their leading '!' (D102).
struct HookTrigger {
    HookTriggerType type = HookTriggerType::Path;
    std::vector<HookOperation> operations;
    std::vector<std::string> targets;
};

} // namespace kpb::hooks
