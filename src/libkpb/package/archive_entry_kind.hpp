// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::package {

/// What a tar entry is. Only the first three may appear in a package (D24, D25).
enum class ArchiveEntryKind : std::uint8_t {
    RegularFile,
    Directory,
    Symlink,
    Hardlink,
    Other, ///< Device, FIFO, socket or anything else.
};

} // namespace kpb::package
