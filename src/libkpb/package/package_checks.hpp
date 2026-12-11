// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "core/expected.hpp"
#include "package/manifest_entry.hpp"

namespace kpb::package {

/// Refuses any entry inside usr/local, tmp, var/tmp, run, var/run or home (D47,
/// D88). The directories themselves may be in the package.
[[nodiscard]] core::Expected<void> check_forbidden_paths(std::span<const ManifestEntry> manifest);

/// A file with setuid, setgid or capabilities may only be in directories that
/// only root can change: owned by root and not writable by group or others,
/// all the way up. Otherwise the owner of a directory could move the file
/// aside and keep it past upgrades and removal (D205).
[[nodiscard]] core::Expected<void>
check_privileged_locations(std::span<const ManifestEntry> manifest);

/// Whether a file entry has setuid, setgid or capabilities.
[[nodiscard]] bool is_privileged(const ManifestEntry& entry) noexcept;

/// Whether a directory with this owner and mode can be changed only by root.
[[nodiscard]] bool is_root_only(std::string_view owner, std::uint32_t mode) noexcept;

/// Every backup path must be a regular file of the package (D50).
[[nodiscard]] core::Expected<void> check_backups(std::span<const ManifestEntry> manifest,
                                                 std::span<const std::string> backups);

} // namespace kpb::package
