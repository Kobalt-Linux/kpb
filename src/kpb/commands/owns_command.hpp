// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb owns <path>` (D159): the package that owns a path.
[[nodiscard]] ExitStatus run_owns(const Invocation& invocation);

} // namespace kpb::cli
