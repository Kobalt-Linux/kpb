// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace kpb::core {

/// Checks that `text` is well-formed UTF-8: no truncated or overlong sequences,
/// no surrogates and nothing above U+10FFFF.
[[nodiscard]] bool is_valid_utf8(std::string_view text) noexcept;

/// True if `text` has an ASCII control character (U+0000 to U+001F, or U+007F),
/// such as a TAB or a line break.
[[nodiscard]] bool has_control_character(std::string_view text) noexcept;

} // namespace kpb::core
