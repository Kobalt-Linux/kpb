// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>
#include <string_view>

namespace kpb::cli {

/// The command line as recorded in the history (D160): the arguments separated
/// by spaces, each one that a shell would split or expand put in single quotes,
/// so that the line can be copied and run again.
[[nodiscard]] std::string command_text(std::span<const std::string> arguments);

/// One argument, quoted for a POSIX shell if it needs to be.
[[nodiscard]] std::string shell_quoted(std::string_view argument);

} // namespace kpb::cli
