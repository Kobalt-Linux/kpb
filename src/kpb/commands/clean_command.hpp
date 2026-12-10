// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb clean [--all]` (D170-D176): removes cached packages and sources.
[[nodiscard]] ExitStatus run_clean(const Invocation& invocation);

} // namespace kpb::cli
