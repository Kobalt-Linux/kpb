// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::package {

/// Type of a .FILES entry. 'h' (hardlink) is reserved and not valid today (D24);
/// devices, FIFOs and sockets are never allowed (D25).
enum class EntryType : std::uint8_t {
    File,      ///< 'f'
    Directory, ///< 'd'
    Symlink,   ///< 'l'
};

} // namespace kpb::package
