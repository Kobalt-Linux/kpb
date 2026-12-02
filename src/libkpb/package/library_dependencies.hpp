// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "package/manifest_entry.hpp"

namespace kpb::package {

/// What the ELF files of a package say about shared libraries (D37).
struct LibraryDependencies {
    /// "so:<soname>" for every SONAME in the package, sorted and unique.
    std::vector<std::string> provides;
    /// "so:<soname>" for every NEEDED the package does not provide itself,
    /// sorted and unique. Whether an installed package provides them is checked
    /// by the build, which has the database.
    std::vector<std::string> depends;
    /// FixedPathLibrary for each NEEDED that is a path rather than a soname (D92).
    std::vector<core::Warning> warnings;
};

/// Reads every regular file of the manifest that is ELF.
[[nodiscard]] core::Expected<LibraryDependencies>
collect_library_dependencies(const std::filesystem::path& root,
                             std::span<const ManifestEntry> manifest);

/// The first regular file of the manifest that is ELF, if any. An architecture-
/// independent package must have none (D50).
[[nodiscard]] core::Expected<std::optional<std::string>>
find_first_elf(const std::filesystem::path& root, std::span<const ManifestEntry> manifest);

} // namespace kpb::package
