// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <expected>
#include <string_view>

#include "core/error.hpp"

namespace kpb::recipe {

// The errors every part of the recipe validation reports.

/// RecipeInvalidValue for one value of a variable.
[[nodiscard]] std::unexpected<core::Error> invalid_value(std::string_view variable,
                                                         std::string_view value);

/// RecipeDuplicateValue: a value that may appear only once.
[[nodiscard]] std::unexpected<core::Error> duplicate_value(std::string_view variable,
                                                           std::string_view value);

} // namespace kpb::recipe
