// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb remove <name...>` (docs/arquitetura.md, section 5.2).
[[nodiscard]] ExitStatus run_remove(const Invocation& invocation);

} // namespace kpb::cli
