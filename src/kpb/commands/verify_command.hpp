// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb verify [name...]` (D161-D167): compares installed packages with the disk.
[[nodiscard]] ExitStatus run_verify(const Invocation& invocation);

} // namespace kpb::cli
