// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>

#include "core/expected.hpp"
#include "package/manifest_entry.hpp"

namespace kpb::package {

/// Refuses any entry inside usr/local, tmp, var/tmp, run, var/run or home (D47,
/// D88). The directories themselves may be in the package.
[[nodiscard]] core::Expected<void> check_forbidden_paths(std::span<const ManifestEntry> manifest);

/// Every backup path must be a regular file of the package (D50).
[[nodiscard]] core::Expected<void> check_backups(std::span<const ManifestEntry> manifest,
                                                 std::span<const std::string> backups);

} // namespace kpb::package
