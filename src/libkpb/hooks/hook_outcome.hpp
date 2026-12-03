// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::hooks {

/// What happened when a hook was due to run.
enum class HookOutcome : std::uint8_t {
    Ran,
    SkippedDependency, ///< A package in Depends is not installed; logged, no warning.
    SkippedExecutable, ///< Exec is missing in the root; a warning is returned.
    Failed,            ///< Ran and failed, without stopping the transaction.
};

} // namespace kpb::hooks
