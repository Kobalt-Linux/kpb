// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string_view>

#include <sys/types.h>

#include "core/expected.hpp"
#include "fs/root_directory.hpp"

namespace kpb::fs {

/// Replaces `file` with `contents` so that a reader sees either the old file or the
/// new one, never a mix, even after a crash: the data goes into "<file>.kpb-tmp",
/// is flushed to disk, renamed over `file`, and the directory is flushed too.
///
/// An existing regular file keeps its mode and owner. A new file, or one that was
/// a symlink, gets `mode_for_new_file`.
[[nodiscard]] core::Expected<void> write_file_atomically(const std::filesystem::path& file,
                                                         std::string_view contents,
                                                         mode_t mode_for_new_file);

/// The same for `relative` below `root`, whose directory is reached inside the
/// root only (D181). Everything happens through that directory's descriptor.
[[nodiscard]] core::Expected<void> write_file_atomically(const RootDirectory& root,
                                                         std::string_view relative,
                                                         std::string_view contents,
                                                         mode_t mode_for_new_file);

} // namespace kpb::fs
