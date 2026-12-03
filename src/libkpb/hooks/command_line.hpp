// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kpb::hooks {

/// Splits an Exec line into arguments (D101): blanks separate them, single and
/// double quotes group them, and nothing is expanded. Returns nothing for an
/// unterminated quote.
[[nodiscard]] std::optional<std::vector<std::string>> split_command_line(std::string_view line);

} // namespace kpb::hooks
