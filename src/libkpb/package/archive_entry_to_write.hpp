// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "package/entry_type.hpp"

namespace kpb::package {

/// A tar header as KPB writes it (D53): names instead of numbers for owners,
/// numeric UID and GID always 0, and capabilities as a pax xattr.
struct ArchiveEntryToWrite {
    std::string path;
    EntryType type = EntryType::File;
    std::uint32_t mode = 0;
    std::string owner;
    std::string group;
    std::uint64_t size = 0;
    std::int64_t mtime = 0;
    std::optional<std::string> symlink_target;
    std::optional<std::vector<std::uint8_t>> capability_xattr;
};

} // namespace kpb::package
