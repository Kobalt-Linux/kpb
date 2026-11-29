// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

#include "package/package_info.hpp"

namespace kpb::package {

/// Writes .KPKGINFO in a fixed key order, starting with "format" (D53, D81).
/// Whatever this writes, parse_package_info() reads back unchanged.
[[nodiscard]] std::string to_package_info_text(const PackageInfo& info);

} // namespace kpb::package
