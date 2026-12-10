// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "core/expected.hpp"

namespace kpb::package {

/// Name of the extended attribute that holds file capabilities.
inline constexpr std::string_view capability_xattr_name = "security.capability";

/// Converts capabilities in cap_from_text(3) notation ("cap_net_raw+ep") into the
/// binary value of the security.capability attribute (struct vfs_cap_data,
/// revision 2), as stored in the package's pax headers (D53).
///
/// This is the only code that touches libcap (D61).
[[nodiscard]] core::Expected<std::vector<std::uint8_t>>
capability_xattr_from_text(std::string_view text);

/// Whether two security.capability values grant the same capabilities. Revision
/// 3 adds a root UID for user namespaces, which is not compared: a value written
/// as revision 2 may be read back as revision 3. Anything unreadable is unequal.
[[nodiscard]] bool same_capabilities(std::span<const std::uint8_t> first,
                                     std::span<const std::uint8_t> second) noexcept;

} // namespace kpb::package
