// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <string_view>

#include "package/package_info.hpp"

namespace kpb::package {

/// The extension of every package file (D13).
inline constexpr std::string_view package_extension = ".kpkg.tar.zst";

/// "<pkgname>-<pkgver>-<pkgrel>-<arch>.kpkg.tar.zst" (docs/spec/pacote.md). The
/// epoch is left out (D51).
[[nodiscard]] std::string package_file_name(const PackageInfo& info);

} // namespace kpb::package
