// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"
#include "package/package_info.hpp"

namespace kpb::build {

/// Reads a package that a build produced the way an installation would: the
/// metadata, every entry against .FILES and every file against its SHA-256
/// (docs/spec/kpbuild.md, step 3; D48). Nothing is written. Returns its
/// .KPKGINFO, or the error that would stop an installation.
[[nodiscard]] core::Expected<package::PackageInfo>
validate_built_package(const std::filesystem::path& file);

} // namespace kpb::build
