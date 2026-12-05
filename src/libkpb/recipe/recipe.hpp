// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "package/optional_dependency.hpp"
#include "package/path_attributes.hpp"
#include "recipe/option_overrides.hpp"
#include "recipe/recipe_functions.hpp"
#include "recipe/source_entry.hpp"
#include "version/constraint.hpp"
#include "version/version.hpp"

namespace kpb::recipe {

/// A KPBUILD that passed every rule of docs/spec/kpbuild.md (D121).
struct Recipe {
    std::string pkgname;
    version::Version version; ///< "[epoch:]pkgver-pkgrel".
    std::string pkgdesc;
    std::optional<std::string> url;
    std::vector<std::string> licenses;
    /// The architecture of the package: "any" or the machine's (D122).
    std::string arch;
    std::vector<version::Constraint> depends;
    std::vector<version::Constraint> makedepends;
    std::vector<version::Constraint> checkdepends;
    std::vector<package::OptionalDependency> optdepends;
    std::vector<version::Constraint> provides;
    std::vector<version::Constraint> conflicts;
    std::vector<version::Constraint> replaces;
    std::vector<std::string> backups;
    std::vector<SourceEntry> sources;
    OptionOverrides options;
    std::optional<std::string> install; ///< A file of the recipe directory.
    std::vector<package::PathAttributes> attributes;
    RecipeFunctions functions;
};

} // namespace kpb::recipe
