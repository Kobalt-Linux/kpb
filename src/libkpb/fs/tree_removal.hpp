// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <system_error>

namespace kpb::fs {

/// Removes `path` and, if it is a directory, everything in it. Every entry is
/// reached through the descriptor of the directory that holds it, opened with
/// O_NOFOLLOW: swapping a directory for a symlink in the meantime cannot make
/// the removal leave the tree, whatever standard library is in use (D196). A
/// symlink is removed, never followed. A missing path is not an error.
[[nodiscard]] std::error_code remove_tree(const std::filesystem::path& path);

} // namespace kpb::fs
