// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/recipe_file_name.hpp"

#include <system_error>

#include "package/field_rules.hpp"

namespace kpb::recipe {

bool is_plain_file_name(std::string_view name) noexcept {
    return name != "." && name != ".." && !name.contains('/') &&
           package::is_valid_single_line_text(name);
}

bool is_recipe_file(const std::filesystem::path& recipe_directory, std::string_view name) {
    std::error_code error;
    return is_plain_file_name(name) &&
           std::filesystem::is_regular_file(
               std::filesystem::symlink_status(recipe_directory / name, error));
}

} // namespace kpb::recipe
