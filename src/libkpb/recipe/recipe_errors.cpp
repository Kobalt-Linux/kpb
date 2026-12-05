// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/recipe_errors.hpp"

#include <string>

namespace kpb::recipe {

std::unexpected<core::Error> invalid_value(std::string_view variable, std::string_view value) {
    return std::unexpected(core::Error(core::ErrorCode::RecipeInvalidValue,
                                       {std::string(variable), std::string(value)}));
}

std::unexpected<core::Error> duplicate_value(std::string_view variable, std::string_view value) {
    return std::unexpected(core::Error(core::ErrorCode::RecipeDuplicateValue,
                                       {std::string(variable), std::string(value)}));
}

} // namespace kpb::recipe
