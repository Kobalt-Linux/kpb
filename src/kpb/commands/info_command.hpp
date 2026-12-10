// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"

namespace kpb::cli {

/// `kpb info <file>` (D159): the metadata of a package file, without installing it.
[[nodiscard]] ExitStatus run_info(const Invocation& invocation);

} // namespace kpb::cli
