// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb files <name>` (D159): the paths of an installed package.
[[nodiscard]] ExitStatus run_files(const Invocation& invocation);

} // namespace kpb::cli
