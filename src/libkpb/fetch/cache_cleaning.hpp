// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/warning.hpp"

namespace kpb::fetch {

/// What `kpb clean` looks at (D170-D172).
struct CacheCleanRequest {
    /// /var/cache/kpb/pkg, only as root; never PKGDEST (D170).
    std::optional<std::filesystem::path> package_cache;
    std::filesystem::path source_cache; ///< SRCDEST
    /// File names of the installed versions, kept unless --all (D171).
    std::set<std::string, std::less<>> installed_packages;
    bool all = false; ///< --all
};

/// One entry to remove: a package or log file, or a source directory.
struct CacheEntry {
    std::filesystem::path path;
    std::uint64_t bytes = 0;
};

/// The entries `kpb clean` would remove (D171, D173): package files that are not
/// installed versions (all of them with --all) and their logs, and every source
/// directory. Only names KPB creates are taken, nothing is followed through a
/// symlink, and nothing with a ".part" file in it, which may be a delivery or a
/// download in progress. A missing cache has nothing to clean.
[[nodiscard]] std::vector<CacheEntry> plan_cache_cleaning(const CacheCleanRequest& request);

/// Removes the entries; each one that cannot be removed is a warning and the
/// rest go on (D175).
[[nodiscard]] std::vector<core::Warning>
remove_cache_entries(const std::vector<CacheEntry>& entries);

} // namespace kpb::fetch
