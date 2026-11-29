// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace kpb::core {

/// Parses a non-empty string made only of ASCII digits.
///
/// Returns nothing for an empty string, any other character (including signs and
/// spaces) or a value that does not fit in 64 bits.
[[nodiscard]] std::optional<std::uint64_t> parse_decimal_uint64(std::string_view text) noexcept;

} // namespace kpb::core
