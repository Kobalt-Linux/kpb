// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

namespace kpb::process {

/// The whole environment of the programs KPB runs as root on behalf of packages,
/// hooks and .INSTALL scripts: nothing inherited, and a fixed PATH (D56, D115).
[[nodiscard]] std::vector<std::string> system_environment();

} // namespace kpb::process
