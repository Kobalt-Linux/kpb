// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

#include "core/error.hpp"

namespace kpb::cli {

/// The exit codes of kpb (D39, D154).
enum class ExitStatus : std::uint8_t {
    Success = 0,
    Failure = 1,
    Usage = 2,
    LockBusy = 3,
    /// Refused by a check: dependency, breakage, conflict, owner, missing build
    /// dependency.
    Refused = 4,
};

/// The exit status for a command that ended with `error`.
[[nodiscard]] ExitStatus exit_status_for(const core::Error& error) noexcept;

} // namespace kpb::cli
