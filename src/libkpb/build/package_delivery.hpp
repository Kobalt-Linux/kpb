// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"

namespace kpb::build {

/// Where a delivered package and its log ended up.
struct DeliveredFiles {
    std::filesystem::path package;
    std::filesystem::path log;
};

/// Copies the package and the build log to PKGDEST (D35), creating it if
/// needed. The log is named after the package, with ".log" in place of
/// ".kpkg.tar.zst".
///
/// Each copy goes to "<name>.part" first and is renamed when complete, so an
/// existing file of the same name is replaced only by a whole one. The package
/// is validated in that copy, which belongs to the caller: whatever the build
/// user does to its own files afterwards cannot change what was checked (D48).
/// What a build hands over to PKGDEST.
struct Delivery {
    const std::filesystem::path& package;
    const std::filesystem::path& log;
    const std::filesystem::path& destination; ///< PKGDEST.
};

[[nodiscard]] core::Expected<DeliveredFiles> deliver_package(const Delivery& delivery);

} // namespace kpb::build
