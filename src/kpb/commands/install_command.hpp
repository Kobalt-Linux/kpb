// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "command_line.hpp"
#include "exit_status.hpp"
#include "transaction/install_options.hpp"

namespace kpb::cli {

/// `kpb install <file...>` (D158, docs/arquitetura.md, section 5.1).
[[nodiscard]] ExitStatus run_install(const Invocation& invocation);

/// Plans, confirms and runs an installation; also used by `kpb build --install`.
[[nodiscard]] ExitStatus install_files(transaction::InstallOptions options, bool assume_yes);

} // namespace kpb::cli
