// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

#include "core/expected.hpp"
#include "package/package_info.hpp"

namespace kpb::package {

/// Reads a .KPKGINFO file and checks every rule of docs/spec/pacote.md (D81).
///
/// Errors carry the 1-based line number where the problem was found.
[[nodiscard]] core::Expected<PackageInfo> parse_package_info(std::string_view text);

} // namespace kpb::package
