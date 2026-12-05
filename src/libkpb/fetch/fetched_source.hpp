// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>

namespace kpb::fetch {

/// A source whose contents matched its sha256sums entry.
struct FetchedSource {
    std::string name;
    /// The checked file: in the recipe directory or in the source cache.
    std::filesystem::path file;
    bool extract = true; ///< False for sources in `noextract`.
};

} // namespace kpb::fetch
