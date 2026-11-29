// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>

#include "package/manifest_entry.hpp"

namespace kpb::package {

/// Writes .FILES, one line per entry in the order given. The caller supplies the
/// entries already sorted and complete; parse_manifest() reads the result back unchanged.
[[nodiscard]] std::string to_manifest_text(std::span<const ManifestEntry> entries);

} // namespace kpb::package
