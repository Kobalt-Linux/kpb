// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <vector>

#include "core/expected.hpp"
#include "fetch/downloader.hpp"
#include "fetch/fetched_source.hpp"
#include "recipe/source_entry.hpp"

namespace kpb::fetch {

/// Where the sources of one build come from.
struct FetchRequest {
    std::span<const recipe::SourceEntry> sources;
    /// The copy of the recipe directory, where local sources are.
    const std::filesystem::path& recipe_directory;
    /// SRCDEST (D35): downloads are kept in SRCDEST/<sha256>/<name> (D124).
    const std::filesystem::path& source_cache;
    /// Used only for sources that are not in the cache yet.
    const Downloader& download;
};

/// Makes every source available and checks it against its sha256sums entry
/// (docs/spec/kpbuild.md, D124):
///
/// - a local source is checked where it is, in the recipe directory;
/// - a download already in the cache is checked and reused, with no network;
/// - otherwise it is downloaded to "<name>.part" in its cache directory,
///   checked, and only then renamed to its final name.
///
/// Fails with SourceHashMismatch (a partial download is removed), with the
/// downloader's error or with file errors. Sources are handled in order and
/// the first failure stops the fetch.
[[nodiscard]] core::Expected<std::vector<FetchedSource>> fetch_sources(const FetchRequest& request);

} // namespace kpb::fetch
