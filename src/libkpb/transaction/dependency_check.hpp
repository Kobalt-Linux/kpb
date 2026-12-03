// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <vector>

#include "core/error.hpp"
#include "core/expected.hpp"
#include "db/package_record.hpp"
#include "db/package_store.hpp"
#include "package/package_info.hpp"
#include "transaction/dependency_view.hpp"

namespace kpb::transaction {

// Checks of step 3 (docs/arquitetura.md). Each returns the problems it found,
// as errors to report together; a failure to read the database is the only
// error that stops a check.

/// The dependencies of the packages being installed must be satisfied after
/// the transaction (UnsatisfiedDependency).
[[nodiscard]] core::Expected<std::vector<core::Error>>
check_new_dependencies(DependencyView& view, std::span<const package::PackageInfo> arriving);

/// Installed packages that stay must not lose a dependency they had (D107):
/// only dependencies on the names of `leaving` packages can change
/// (BrokenDependency).
[[nodiscard]] core::Expected<std::vector<core::Error>>
check_dependents(DependencyView& view, db::PackageStore& store,
                 std::span<const db::PackageRecord> leaving);

/// conflicts in both directions, between packages being installed and the
/// packages present after the transaction (D108, PackageConflict). A conflict
/// never applies to the package itself (D55).
[[nodiscard]] core::Expected<std::vector<core::Error>>
check_conflicts(DependencyView& view, db::PackageStore& store,
                std::span<const package::PackageInfo> arriving);

} // namespace kpb::transaction
