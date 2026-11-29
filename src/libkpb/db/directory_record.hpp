// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>

namespace kpb::db {

/// One row of the dirs table. Unlike files, a directory may belong to several
/// packages at once (usr/lib, for instance).
struct DirectoryRecord {
    std::string path; ///< Relative to the root, without a leading '/'.
    std::uint32_t mode = 0;
    std::string owner_name;
    std::string group_name;
    std::uint32_t uid = 0;
    std::uint32_t gid = 0;
};

} // namespace kpb::db
