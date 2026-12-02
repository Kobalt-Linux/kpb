// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "package/manifest_entry.hpp"
#include "package/package_options.hpp"
#include "package/path_attributes.hpp"

namespace kpb::package {

/// What the post-processing of a build needs (docs/spec/kpbuild.md).
struct PostProcessingRequest {
    const std::filesystem::path& package_root;    ///< $pkgdir
    const std::filesystem::path& build_directory; ///< <builddir>, searched for in files
    std::span<const PathAttributes> attributes;   ///< `attrs`
    std::span<const std::string> backups;         ///< `backup`
    bool architecture_independent;                ///< arch=('any')
    PackageOptions options;
};

/// The package as it will be written, plus what the build still has to check
/// against the database: the so: dependencies (D37) and the owners in use (D32).
struct PostProcessingResult {
    std::vector<ManifestEntry> manifest;
    std::vector<std::string> library_provides; ///< Empty with !autodeps.
    std::vector<std::string> library_depends;  ///< Empty with !autodeps.
    std::vector<core::Warning> warnings;
};

/// Runs every post-processing step, in this order:
///
/// 1. changes on disk: `!docs`, `!staticlibs` (D90), hardlinks into symlinks
///    (D24), then strip (D89);
/// 2. scan of the package root;
/// 3. checks: forbidden paths (D88), backups (D50);
/// 4. `attrs`, privileges declared or refused (D16), other xattrs dropped (D26);
/// 5. ELF: no ELF in an "any" package (D50), so: dependencies (D37);
/// 6. warnings for files that embed the build directory.
[[nodiscard]] core::Expected<PostProcessingResult>
post_process(const PostProcessingRequest& request);

} // namespace kpb::package
