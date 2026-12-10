// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "core/expected.hpp"
#include "process/output_copy.hpp"
#include "recipe/recipe.hpp"

namespace kpb::recipe {

/// The file name of a recipe inside its directory.
inline constexpr std::string_view recipe_file_name = "KPBUILD";

/// How to read a recipe.
struct RecipeReadRequest {
    /// The directory holding the KPBUILD; also its working directory.
    const std::filesystem::path& recipe_directory;
    /// The kpbuild-dump script (docs/arquitetura.md, 2.1).
    const std::filesystem::path& dump_program;
    /// The whole environment of bash, as "NAME=value" entries (D120).
    std::span<const std::string> environment;
    /// The machine the package is built for (D122).
    std::string_view machine;
    /// Where what the KPBUILD prints goes: the build log and the frontend (D132).
    std::optional<process::OutputCopy> output_copy;
};

/// Sources the KPBUILD with bash through kpbuild-dump and validates what it
/// declares (D119-D123). Whatever the KPBUILD prints goes to `output_copy`, or
/// to standard error without one.
///
/// Fails with RecipeSourceFailed if bash cannot source it, with the process
/// errors if bash cannot run at all, and with the errors of validate_recipe().
[[nodiscard]] core::Expected<Recipe> read_recipe(const RecipeReadRequest& request);

} // namespace kpb::recipe
