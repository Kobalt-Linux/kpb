// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::db {

/// The lists kept in relations.kind. makedepends and checkdepends are not
/// stored: they no longer matter once a package is installed.
enum class RelationKind : std::uint8_t {
    Depends,
    Optdepends,
    Provides,
    Conflicts,
    Replaces,
};

} // namespace kpb::db
