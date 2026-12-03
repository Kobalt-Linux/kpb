// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <functional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "db/backup_record.hpp"
#include "db/file_record.hpp"

namespace kpb::transaction {

/// The files of a package version that leaves the system.
struct LeavingFiles {
    std::span<const db::FileRecord> files;
    std::span<const db::BackupRecord> backups;
    /// Paths to leave alone: they now belong to another package or version (D109).
    const std::set<std::string, std::less<>>& keep;
};

/// Deletes files and symlinks (step 5 of the removal, D45). A backup file that
/// differs from the hash recorded for it is renamed to <path>.kpbsave instead,
/// replacing any older one, with a warning (D113). A file already gone is
/// ignored (D117).
[[nodiscard]] core::Expected<std::vector<core::Warning>>
remove_files(const std::filesystem::path& root, const LeavingFiles& leaving);

/// Removes directories that are empty, deepest first (step 6 of the removal).
/// The caller passes only directories no remaining package references; one that
/// is not empty, or is not a directory, is left in place.
void remove_empty_directories(const std::filesystem::path& root,
                              std::vector<std::string> directories);

} // namespace kpb::transaction
