// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "package/manifest_entry.hpp"

namespace kpb::package {

/// Warns about every file of the package whose contents embed the path of the
/// build directory (docs/spec/kpbuild.md): such a file usually points at
/// something that will not exist on the installed system.
[[nodiscard]] core::Expected<std::vector<core::Warning>>
find_build_directory_references(const std::filesystem::path& root,
                                std::span<const ManifestEntry> manifest,
                                const std::filesystem::path& build_directory);

} // namespace kpb::package
