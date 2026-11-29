// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/constraint.hpp"

#include <utility>

#include "version/name_rules.hpp"
#include "version/version_comparison.hpp"

namespace kpb::version {

namespace {

constexpr std::string_view operator_characters = "<>=";

std::unexpected<core::Error> invalid_constraint(std::string_view text) {
    return std::unexpected(core::Error(core::ErrorCode::InvalidConstraint, {std::string(text)}));
}

/// The operator symbol at the start of `text`: two characters if they form
/// "<=" or ">=", otherwise one.
std::string_view leading_operator_symbol(std::string_view text) noexcept {
    if (text.starts_with("<=") || text.starts_with(">=")) {
        return text.substr(0, 2);
    }
    return text.substr(0, 1);
}

bool order_satisfies(ConstraintOperator op, std::weak_ordering order) noexcept {
    switch (op) {
    case ConstraintOperator::Equal:
        return std::is_eq(order);
    case ConstraintOperator::Less:
        return std::is_lt(order);
    case ConstraintOperator::LessOrEqual:
        return std::is_lteq(order);
    case ConstraintOperator::Greater:
        return std::is_gt(order);
    case ConstraintOperator::GreaterOrEqual:
        return std::is_gteq(order);
    }
    return false;
}

} // namespace

core::Expected<Constraint> Constraint::parse(std::string_view text) {
    const auto operator_start = text.find_first_of(operator_characters);
    const std::string_view name = text.substr(0, operator_start);
    if (!is_valid_relation_name(name)) {
        return invalid_constraint(text);
    }

    if (operator_start == std::string_view::npos) {
        return Constraint(std::string(name), std::nullopt, std::nullopt);
    }

    const std::string_view after_name = text.substr(operator_start);
    const std::string_view symbol = leading_operator_symbol(after_name);
    const auto op = operator_from_symbol(symbol);
    if (!op) {
        return invalid_constraint(text);
    }

    auto version = Version::parse(after_name.substr(symbol.size()), PkgrelPolicy::Optional);
    if (!version) {
        return invalid_constraint(text);
    }

    return Constraint(std::string(name), op, std::move(*version));
}

Constraint::Constraint(std::string name, std::optional<ConstraintOperator> op,
                       std::optional<Version> version)
    : name_(std::move(name)), op_(op), version_(std::move(version)) {}

const std::string& Constraint::name() const noexcept {
    return name_;
}

std::optional<ConstraintOperator> Constraint::op() const noexcept {
    return op_;
}

const std::optional<Version>& Constraint::version() const noexcept {
    return version_;
}

bool Constraint::is_satisfied_by(const Version& candidate) const {
    if (!op_ || !version_) {
        return true;
    }
    return order_satisfies(*op_, compare(candidate, *version_));
}

std::string Constraint::to_string() const {
    std::string text = name_;
    if (op_ && version_) {
        text += to_symbol(*op_);
        text += version_->to_string();
    }
    return text;
}

} // namespace kpb::version
