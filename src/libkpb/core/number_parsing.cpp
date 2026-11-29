// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/number_parsing.hpp"

#include <limits>

#include "core/ascii.hpp"

namespace kpb::core {

std::optional<std::uint64_t> parse_decimal_uint64(std::string_view text) noexcept {
    if (text.empty()) {
        return std::nullopt;
    }

    constexpr std::uint64_t max_value = std::numeric_limits<std::uint64_t>::max();
    std::uint64_t value = 0;

    for (const char character : text) {
        if (!is_ascii_digit(character)) {
            return std::nullopt;
        }
        const auto digit = static_cast<std::uint64_t>(character - '0');
        if (value > (max_value - digit) / 10) {
            return std::nullopt; // the next step would overflow
        }
        value = (value * 10) + digit;
    }
    return value;
}

} // namespace kpb::core
