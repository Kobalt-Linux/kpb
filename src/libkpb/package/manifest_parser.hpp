// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>
#include <vector>

#include "core/expected.hpp"
#include "package/manifest_entry.hpp"

namespace kpb::package {

/// Reads a .FILES manifest and checks every rule of docs/spec/pacote.md (D53, D54,
/// D82): field syntax, strictly increasing byte order of paths, and that every
/// parent directory is listed before its contents.
///
/// Errors carry the 1-based line number where the problem was found.
[[nodiscard]] core::Expected<std::vector<ManifestEntry>> parse_manifest(std::string_view text);

} // namespace kpb::package
