// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb history` (D159): the transactions, oldest first.
[[nodiscard]] ExitStatus run_history(const Invocation& invocation);

} // namespace kpb::cli
