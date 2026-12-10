// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb mark <name...> --explicit|--deps` (D42).
[[nodiscard]] ExitStatus run_mark(const Invocation& invocation);

} // namespace kpb::cli
