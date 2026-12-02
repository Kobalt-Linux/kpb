// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>

#include "core/expected.hpp"
#include "package/manifest_entry.hpp"
#include "package/package_info.hpp"

namespace kpb::package {

/// zstd level used unless build.conf says otherwise (D53).
inline constexpr int default_compression_level = 19;

/// Everything that goes into a package.
struct PackageContents {
    const PackageInfo& info;
    std::span<const ManifestEntry> manifest; ///< In byte order, as .FILES requires.
    const std::optional<std::string>& install_script;
    const std::filesystem::path& source_root; ///< The $pkgdir the manifest describes.
};

/// Writes a .kpkg.tar.zst (docs/spec/pacote.md, D53).
///
/// - .KPKGINFO, .FILES and .INSTALL come first, then the payload in manifest order.
/// - Owners are written by name with numeric UID and GID 0; capabilities also go
///   into the security.capability pax xattr.
/// - Every mtime is capped at the build date (SOURCE_DATE_EPOCH, D50).
/// - Each file is hashed again while it is written; if it changed since the
///   manifest was made, writing stops with PackageSourceChanged.
/// - The archive is written to "<output>.part" and renamed only once complete, so
///   a failure never leaves a truncated package under the final name.
[[nodiscard]] core::Expected<void> write_package(const std::filesystem::path& output,
                                                 const PackageContents& contents,
                                                 int compression_level = default_compression_level);

} // namespace kpb::package
