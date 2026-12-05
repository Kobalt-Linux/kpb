// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

#include "core/expected.hpp"
#include "recipe/recipe_dump.hpp"

namespace kpb::recipe {

/// Reads the output of kpbuild-dump (D119): records of NUL-terminated items,
/// "name - value" for a string, "name count values..." for an array, and one
/// "functions count names..." record.
///
/// Fails with RecipeInvalidDump on anything else: a truncated record, a bad
/// count, a name given twice.
[[nodiscard]] core::Expected<RecipeDump> parse_recipe_dump(std::string_view output);

} // namespace kpb::recipe
