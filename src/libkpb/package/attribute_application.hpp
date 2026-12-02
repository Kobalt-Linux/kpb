// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "package/manifest_entry.hpp"
#include "package/path_attributes.hpp"

namespace kpb::package {

/// Turns the manifest scanned from disk into what the package declares
/// (docs/spec/kpbuild.md, D15, D16, D26):
///
/// - each `attrs` path must exist, be listed once and use valid values: owners
///   by name, a mode up to 07777 (not on symlinks), capabilities only on files;
/// - a setuid or setgid bit, or a security.capability attribute, found on disk
///   without an `attrs` entry for that path is an error (D16);
/// - every other extended attribute found on disk is dropped with a warning (D26);
/// - paths without `attrs` keep root:root and the disk mode without the special
///   bits; paths with `attrs` get exactly what was declared.
[[nodiscard]] core::Expected<std::vector<core::Warning>>
apply_attributes(const std::filesystem::path& root, std::vector<ManifestEntry>& manifest,
                 std::span<const PathAttributes> attributes);

} // namespace kpb::package
