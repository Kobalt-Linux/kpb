// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>

#include "core/expected.hpp"
#include "fs/root_directory.hpp"

namespace kpb::accounts {

/// The ranges automatic system IDs are taken from (D31, Kobalt K2).
struct SystemIdRanges {
    std::uint32_t uid_min = 100;
    std::uint32_t uid_max = 999;
    std::uint32_t gid_min = 100;
    std::uint32_t gid_max = 999;
};

/// Reads SYS_UID_MIN, SYS_UID_MAX, SYS_GID_MIN and SYS_GID_MAX from
/// "<root>/etc/login.defs", reached inside the root only (D181). A missing file
/// or key keeps the default 100-999 (D31).
[[nodiscard]] core::Expected<SystemIdRanges> read_system_id_ranges(const fs::RootDirectory& root);

} // namespace kpb::accounts
