// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb build [dir]` (D157): builds the recipe and, with --install, installs the package.
[[nodiscard]] ExitStatus run_build(const Invocation& invocation);

} // namespace kpb::cli
