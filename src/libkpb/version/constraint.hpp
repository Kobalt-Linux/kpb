// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "core/expected.hpp"
#include "version/constraint_operator.hpp"
#include "version/version.hpp"

namespace kpb::version {

/// A name with an optional version requirement, as used in depends, conflicts
/// and provides: "glibc", "glibc>=2.40", "sh=5.2" (docs/spec/versoes.md).
///
/// Which operators each list accepts is checked by whoever reads that list.
class Constraint {
public:
    [[nodiscard]] static core::Expected<Constraint> parse(std::string_view text);

    [[nodiscard]] const std::string& name() const noexcept;

    /// Present together with version(), or both absent for a bare name.
    [[nodiscard]] std::optional<ConstraintOperator> op() const noexcept;
    [[nodiscard]] const std::optional<Version>& version() const noexcept;

    /// Whether `candidate` meets the version requirement. A bare name accepts
    /// any version. The name itself is not compared.
    [[nodiscard]] bool is_satisfied_by(const Version& candidate) const;

    [[nodiscard]] std::string to_string() const;

private:
    Constraint(std::string name, std::optional<ConstraintOperator> op,
               std::optional<Version> version);

    std::string name_;
    std::optional<ConstraintOperator> op_;
    std::optional<Version> version_;
};

} // namespace kpb::version
