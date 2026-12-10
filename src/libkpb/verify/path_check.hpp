// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <vector>

#include "db/directory_record.hpp"
#include "db/file_record.hpp"
#include "fs/root_directory.hpp"
#include "verify/finding.hpp"

namespace kpb::verify {

/// Where a path is checked and for which package.
struct PathContext {
    const fs::RootDirectory& root;
    const std::string& package;
    bool is_backup = false; ///< A content change is then a note (D163).
};

/// Compares a file or symlink of the database with the disk, without following
/// a symlink at the path itself (D162). Findings are appended to `findings`.
void check_file(const PathContext& context, const db::FileRecord& file,
                std::vector<Finding>& findings);

/// Compares a directory of the database with the disk (D162).
void check_directory(const PathContext& context, const db::DirectoryRecord& directory,
                     std::vector<Finding>& findings);

} // namespace kpb::verify
