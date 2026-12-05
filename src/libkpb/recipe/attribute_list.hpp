// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "package/path_attributes.hpp"

namespace kpb::recipe {

/// Reads the `attrs` array (docs/spec/kpbuild.md): each item is a package path
/// followed by at least one of owner=, group=, mode= (octal) and caps=,
/// separated by spaces or tabs.
///
/// A malformed item, an unknown or repeated key is RecipeInvalidValue; a path
/// given twice is RecipeDuplicateValue (D93). Whether `caps` is valid
/// cap_from_text(3) notation is left to the post-processing.
[[nodiscard]] core::Expected<std::vector<package::PathAttributes>>
read_attributes(std::span<const std::string> entries);

} // namespace kpb::recipe
