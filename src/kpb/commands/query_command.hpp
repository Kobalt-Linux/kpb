// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb query [name]` (D159): lists installed packages, or shows one.
[[nodiscard]] ExitStatus run_query(const Invocation& invocation);

} // namespace kpb::cli
