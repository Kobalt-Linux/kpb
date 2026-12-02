// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"

namespace kpb::package {

/// Turns hardlinks inside a package root into relative symlinks (D24).
///
/// Files that share an inode form a group. The first path of the group, in byte
/// order, stays a regular file; every other one becomes a symlink to it, and a
/// HardlinkConverted warning is returned for each. A file whose other links lie
/// outside the root is left alone. Must run before stripping, which would
/// otherwise break the links and leave silent copies.
[[nodiscard]] core::Expected<std::vector<core::Warning>>
convert_hardlinks(const std::filesystem::path& root);

} // namespace kpb::package
