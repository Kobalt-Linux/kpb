// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/constraint_operator.hpp"

namespace kpb::version {

std::string_view to_symbol(ConstraintOperator op) noexcept {
    switch (op) {
    case ConstraintOperator::Equal:
        return "=";
    case ConstraintOperator::Less:
        return "<";
    case ConstraintOperator::LessOrEqual:
        return "<=";
    case ConstraintOperator::Greater:
        return ">";
    case ConstraintOperator::GreaterOrEqual:
        return ">=";
    }
    return "";
}

std::optional<ConstraintOperator> operator_from_symbol(std::string_view symbol) noexcept {
    if (symbol == "=") {
        return ConstraintOperator::Equal;
    }
    if (symbol == "<") {
        return ConstraintOperator::Less;
    }
    if (symbol == "<=") {
        return ConstraintOperator::LessOrEqual;
    }
    if (symbol == ">") {
        return ConstraintOperator::Greater;
    }
    if (symbol == ">=") {
        return ConstraintOperator::GreaterOrEqual;
    }
    return std::nullopt;
}

} // namespace kpb::version
