// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "core/expected.hpp"

namespace kpb::fs {

/// Names of the extended attributes of a path, without following a symlink.
/// ACLs and security labels are extended attributes too (system.posix_acl_*,
/// security.selinux). A file system without xattr support gives an empty list.
[[nodiscard]] core::Expected<std::vector<std::string>>
list_extended_attributes(const std::filesystem::path& path);

/// The value of one extended attribute of a path, without following a symlink,
/// or nothing if the path does not have it.
[[nodiscard]] core::Expected<std::optional<std::vector<std::uint8_t>>>
read_extended_attribute(const std::filesystem::path& path, const std::string& name);

} // namespace kpb::fs
