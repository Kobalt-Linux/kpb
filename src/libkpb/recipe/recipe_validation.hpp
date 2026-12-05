// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string_view>

#include "core/expected.hpp"
#include "recipe/recipe.hpp"
#include "recipe/recipe_dump.hpp"

namespace kpb::recipe {

/// What the validation needs besides the dump.
struct RecipeContext {
    /// Where local sources and the `install` file are looked up.
    const std::filesystem::path& recipe_directory;
    /// The machine the package is built for, as uname(2) names it (D122).
    std::string_view machine;
};

/// Checks every rule of docs/spec/kpbuild.md on what kpbuild-dump printed (D121)
/// and returns the recipe. The first rule broken is reported:
///
/// - RecipeMissingVariable for pkgname, pkgver, pkgrel, pkgdesc, license or arch;
/// - RecipeWrongType for a string given as an array or the other way around;
/// - RecipeInvalidValue, RecipeDuplicateValue, RecipeMissingFile and
///   RecipeChecksumCount for bad values;
/// - RecipeArchitectureMismatch when `arch` names neither "any" nor the machine;
/// - RecipeMissingPackageFunction without package().
[[nodiscard]] core::Expected<Recipe> validate_recipe(const RecipeDump& dump,
                                                     const RecipeContext& context);

} // namespace kpb::recipe
