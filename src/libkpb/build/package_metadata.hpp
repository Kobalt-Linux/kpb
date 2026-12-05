// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "core/expected.hpp"
#include "package/package_info.hpp"
#include "package/post_processing.hpp"
#include "recipe/recipe.hpp"

namespace kpb::build {

/// What goes into .KPKGINFO besides the recipe.
struct MetadataInputs {
    const recipe::Recipe& recipe;
    const package::PostProcessingResult& processed;
    std::int64_t builddate; ///< SOURCE_DATE_EPOCH (D50).
    const std::optional<std::string>& packager;
};

/// The .KPKGINFO of the package: the fields of the recipe, the so: entries
/// found in the ELF files (D37) after the declared ones, the build date and
/// the installed size, the sum of the file sizes of the manifest.
[[nodiscard]] core::Expected<package::PackageInfo> package_info_for(const MetadataInputs& inputs);

} // namespace kpb::build
