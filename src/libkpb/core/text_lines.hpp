// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>
#include <vector>

namespace kpb::core {

/// Splits text at '\n'. A final line break is optional and does not produce an
/// extra empty line; empty text gives no lines. Lines keep any other character,
/// including '\r', for the caller to judge.
[[nodiscard]] std::vector<std::string_view> split_lines(std::string_view text);

} // namespace kpb::core
