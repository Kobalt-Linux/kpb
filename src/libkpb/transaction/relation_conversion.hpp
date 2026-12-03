// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "db/package_record.hpp"
#include "db/relation_record.hpp"
#include "package/package_info.hpp"
#include "version/constraint.hpp"
#include "version/version.hpp"

namespace kpb::transaction {

// The database keeps relations and versions as text, so that the db module does
// not depend on the version module. These functions convert in both directions.

/// The constraint a stored relation describes ("glibc>=2.40").
[[nodiscard]] core::Expected<version::Constraint>
constraint_from_record(const db::RelationRecord& relation);

/// A stored version text: a package's full version or a provides version.
[[nodiscard]] core::Expected<version::Version> version_from_text(const std::string& text);

/// "[epoch:]pkgver-pkgrel" of an installed package.
[[nodiscard]] std::string version_text_of(const db::PackageRecord& package);

/// The relations rows of a package being installed: depends, optdepends,
/// provides, conflicts and replaces, in that order.
[[nodiscard]] std::vector<db::RelationRecord> relations_of(const package::PackageInfo& info);

/// The names a package answers to: its own and those it provides.
[[nodiscard]] std::vector<std::string> names_of(const package::PackageInfo& info);
[[nodiscard]] std::vector<std::string> names_of(const db::PackageRecord& package);

/// Names of the packages this package depends on, without versions.
[[nodiscard]] std::vector<std::string> dependency_names_of(const package::PackageInfo& info);
[[nodiscard]] std::vector<std::string> dependency_names_of(const db::PackageRecord& package);

} // namespace kpb::transaction
