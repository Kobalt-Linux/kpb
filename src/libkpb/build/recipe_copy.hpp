// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"

namespace kpb::build {

/// Copies the recipe directory to `destination`, which must not exist (D14,
/// D131). Directories and regular files are copied; symlinks are copied as
/// symlinks, never followed, so the copy cannot pull in a file the build user
/// could not read. A FIFO, device or socket is BuildRecipeSpecialFile.
///
/// The copy walks the tree once, through directory descriptors, and takes each
/// type from the entry it opened: the owner of the recipe cannot swap an entry
/// for a symlink or a FIFO between a check and the copy (D194).
[[nodiscard]] core::Expected<void> copy_recipe(const std::filesystem::path& recipe_directory,
                                               const std::filesystem::path& destination);

} // namespace kpb::build
