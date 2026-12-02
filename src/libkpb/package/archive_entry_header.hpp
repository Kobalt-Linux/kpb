// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "package/archive_entry_kind.hpp"

namespace kpb::package {

/// The parts of a tar header that a package is checked against. Numeric UID and
/// GID are left out on purpose: they are ignored (D53).
struct ArchiveEntryHeader {
    std::string path; ///< As stored, before any normalisation.
    ArchiveEntryKind kind = ArchiveEntryKind::Other;
    std::uint32_t permissions = 0;         ///< The 07777 bits.
    std::optional<std::string> owner_name; ///< uname
    std::optional<std::string> group_name; ///< gname
    std::uint64_t size = 0;
    std::optional<std::string> symlink_target;
};

} // namespace kpb::package
