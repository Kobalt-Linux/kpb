// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "db/package_store.hpp"
#include "package/package_info.hpp"
#include "version/constraint.hpp"

namespace kpb::transaction {

/// Whether a package that is about to be installed satisfies a constraint, by
/// its name or by something it provides (docs/spec/versoes.md, "Satisfação").
[[nodiscard]] bool package_satisfies(const package::PackageInfo& info,
                                     const version::Constraint& constraint);

/// Who satisfies a constraint before and after a transaction (D107).
///
/// "Before" is the database as it is. "After" leaves out the packages the
/// transaction removes or replaces with another version, and adds the ones it
/// installs.
class DependencyView {
public:
    DependencyView(db::PackageStore& store, std::set<std::string, std::less<>> leaving,
                   std::span<const package::PackageInfo> arriving);

    /// Names of the installed packages that satisfy `constraint` now.
    [[nodiscard]] core::Expected<std::vector<std::string>>
    providers_before(const version::Constraint& constraint);

    /// Names of the packages that will satisfy `constraint` after the transaction.
    [[nodiscard]] core::Expected<std::vector<std::string>>
    providers_after(const version::Constraint& constraint);

    [[nodiscard]] bool is_leaving(std::string_view name) const;

private:
    db::PackageStore& store_;
    std::set<std::string, std::less<>> leaving_;
    std::span<const package::PackageInfo> arriving_;
};

} // namespace kpb::transaction
