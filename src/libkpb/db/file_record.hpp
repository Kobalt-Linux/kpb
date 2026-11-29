// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "core/sha256_digest.hpp"
#include "db/file_type.hpp"

namespace kpb::db {

/// One row of the files table: a file or symlink owned by exactly one package.
///
/// Owners are kept both by name, the package's intent, and by the number
/// resolved at installation, which `kpb verify` compares (D15).
struct FileRecord {
    std::string path; ///< Relative to the root, without a leading '/'.
    FileType type = FileType::File;
    std::uint32_t mode = 0;
    std::string owner_name;
    std::string group_name;
    std::uint32_t uid = 0;
    std::uint32_t gid = 0;
    std::optional<std::string> caps; ///< cap_from_text(3) notation.
    std::uint64_t size = 0;
    std::optional<core::Sha256Digest> sha256; ///< Absent for symlinks.
    std::optional<std::string> link_target;   ///< Present only for symlinks.
};

} // namespace kpb::db
