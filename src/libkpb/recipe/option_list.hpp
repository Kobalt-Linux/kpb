// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>

#include "core/expected.hpp"
#include "recipe/option_overrides.hpp"

namespace kpb::recipe {

/// Reads the `options` array: "strip" or "!strip", and the same for check,
/// docs, staticlibs and autodeps. An unknown option is RecipeInvalidValue; one
/// switch named twice, even with the same sign, is RecipeDuplicateValue (D121).
[[nodiscard]] core::Expected<OptionOverrides> read_options(std::span<const std::string> options);

} // namespace kpb::recipe
