// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

#include "core/expected.hpp"
#include "package/manifest_entry.hpp"

namespace kpb::package {

/// Builds the manifest of a package root ($pkgdir) as it is on disk.
///
/// Entries come in byte order, every file with its size and SHA-256 and every
/// symlink with its target. Each entry gets the permission bits found on disk
/// and root:root as owner: applying `attrs` and the other post-processing rules
/// (D15, D16) is a later step. Devices, FIFOs and sockets are refused (D25), and
/// so is any path that breaks the package path rules (D53). Symlinks are never
/// followed.
[[nodiscard]] core::Expected<std::vector<ManifestEntry>>
scan_package_root(const std::filesystem::path& root);

/// The installed size of a package: the sum of its file sizes (.KPKGINFO `size`).
[[nodiscard]] std::uint64_t installed_size(std::span<const ManifestEntry> manifest) noexcept;

} // namespace kpb::package
