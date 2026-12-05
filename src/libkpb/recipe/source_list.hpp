// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "recipe/source_entry.hpp"

namespace kpb::recipe {

/// The three arrays that describe the sources of a KPBUILD.
struct SourceLists {
    std::span<const std::string> sources;
    std::span<const std::string> sha256sums;
    std::span<const std::string> noextract;
};

/// Reads the sources (docs/spec/kpbuild.md, D121, D123, D125):
///
/// - "name::url" downloads `url` as `name`; a bare URL is named after the last
///   component of its path. URLs are https, http or ftp.
/// - Anything else is a file of the recipe directory, given by a plain name.
/// - Each source has one sha256sums entry, in order, of 64 lowercase hex digits.
/// - Each noextract item names a source.
///
/// Errors: RecipeInvalidValue, RecipeDuplicateValue (two sources with the same
/// name), RecipeMissingFile (a local source that is not in the recipe directory)
/// and RecipeChecksumCount.
[[nodiscard]] core::Expected<std::vector<SourceEntry>>
read_sources(const SourceLists& lists, const std::filesystem::path& recipe_directory);

} // namespace kpb::recipe
