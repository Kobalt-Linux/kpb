// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "package/optional_dependency.hpp"
#include "version/constraint.hpp"
#include "version/version.hpp"

namespace kpb::package {

/// The only .KPKGINFO format this build reads and writes.
inline constexpr std::int64_t package_info_format = 1;

/// The contents of .KPKGINFO (docs/spec/pacote.md, D44, D81).
///
/// A value of this type has already passed every rule of the format: names,
/// versions and constraints are valid, and each list holds only what its key allows.
struct PackageInfo {
    std::string pkgname;
    version::Version version; ///< Full version: "[epoch:]pkgver-pkgrel".
    std::string pkgdesc;
    std::optional<std::string> url;
    std::string arch;
    std::int64_t builddate = 0; ///< SOURCE_DATE_EPOCH of the build (D50).
    std::optional<std::string> packager;
    std::uint64_t size = 0; ///< Installed size in bytes.

    std::vector<std::string> licenses; ///< At least one.
    std::vector<version::Constraint> depends;
    std::vector<OptionalDependency> optdepends;
    std::vector<version::Constraint> provides; ///< Only "=" or no version (D55).
    std::vector<version::Constraint> conflicts;
    std::vector<version::Constraint> replaces;
    std::vector<std::string> backups; ///< Package paths.
};

} // namespace kpb::package
