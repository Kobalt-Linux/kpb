// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <string_view>

namespace kpb::core {

/// Checks that `text` is well-formed UTF-8: no truncated or overlong sequences,
/// no surrogates and nothing above U+10FFFF.
[[nodiscard]] bool is_valid_utf8(std::string_view text) noexcept;

/// The length of the well-formed sequence that starts `text` (1 to 4), or 0
/// if `text` does not start with one: an invalid byte, or a sequence cut short.
[[nodiscard]] std::size_t leading_sequence_length(std::string_view text) noexcept;

/// True if `text` is the beginning of a well-formed multi-byte sequence that
/// was cut short, as at the end of a chunk of output.
[[nodiscard]] bool is_truncated_sequence(std::string_view text) noexcept;

/// True if `text` has an ASCII control character (U+0000 to U+001F, or U+007F),
/// such as a TAB or a line break.
[[nodiscard]] bool has_control_character(std::string_view text) noexcept;

} // namespace kpb::core
