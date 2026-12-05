// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string_view>

namespace kpb::recipe {

/// A name that stays inside one directory (D123): not empty, not "." or "..",
/// without '/', valid UTF-8 and with no control characters. Local sources, the
/// `install` file and the names of downloads all follow it.
[[nodiscard]] bool is_plain_file_name(std::string_view name) noexcept;

/// Whether `name` is a regular file of the recipe directory. A symlink is not:
/// sources are read without following links.
[[nodiscard]] bool is_recipe_file(const std::filesystem::path& recipe_directory,
                                  std::string_view name);

} // namespace kpb::recipe
