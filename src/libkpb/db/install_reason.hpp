// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::db {

/// Why a package is installed (packages.reason, D42).
enum class InstallReason : std::uint8_t {
    Explicit,   ///< Asked for by the user.
    Dependency, ///< Installed to satisfy another package; a candidate orphan.
};

} // namespace kpb::db
