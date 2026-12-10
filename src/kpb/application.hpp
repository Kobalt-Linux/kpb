// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>

namespace kpb::cli {

/// Runs kpb with its command line (the program name first) and returns the
/// exit status.
[[nodiscard]] int run_application(std::span<const std::string> arguments);

} // namespace kpb::cli
