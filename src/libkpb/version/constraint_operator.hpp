// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace kpb::version {

/// Comparison operator of a constraint such as "glibc>=2.40".
enum class ConstraintOperator : std::uint8_t {
    Equal,          ///< =
    Less,           ///< <
    LessOrEqual,    ///< <=
    Greater,        ///< >
    GreaterOrEqual, ///< >=
};

/// The operator as written in recipes and packages.
[[nodiscard]] std::string_view to_symbol(ConstraintOperator op) noexcept;

/// The operator written exactly as `symbol`, if it is one of the five above.
[[nodiscard]] std::optional<ConstraintOperator>
operator_from_symbol(std::string_view symbol) noexcept;

} // namespace kpb::version
