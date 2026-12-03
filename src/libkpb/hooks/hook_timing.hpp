// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::hooks {

/// When a hook runs: the `When` key.
enum class HookTiming : std::uint8_t {
    PreTransaction,
    PostTransaction,
};

} // namespace kpb::hooks
