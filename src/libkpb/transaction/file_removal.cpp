// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/file_removal.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>

#include <unistd.h>

#include "transaction/disk_hash.hpp"

namespace kpb::transaction {

namespace {

constexpr std::string_view saved_suffix = ".kpbsave";

const db::BackupRecord* backup_record_for(std::span<const db::BackupRecord> backups,
                                          const std::string& path) {
    const auto found = std::ranges::find(backups, path, &db::BackupRecord::path);
    return found == backups.end() ? nullptr : &*found;
}

/// Whether a backup file on disk is not the one the package installed.
core::Expected<bool> is_modified(const std::filesystem::path& path,
                                 const db::BackupRecord& backup) {
    auto on_disk = hash_of_regular_file(path);
    if (!on_disk) {
        return std::unexpected(on_disk.error());
    }
    return on_disk->has_value() && **on_disk != backup.sha256;
}

std::unexpected<core::Error> failure(core::ErrorCode code, const std::filesystem::path& path) {
    const int error_number = errno;
    return std::unexpected(core::Error(code, {path.string(), std::to_string(error_number)}));
}

} // namespace

core::Expected<std::vector<core::Warning>> remove_files(const std::filesystem::path& root,
                                                        const LeavingFiles& leaving) {
    std::vector<core::Warning> warnings;
    for (const db::FileRecord& file : leaving.files) {
        if (leaving.keep.contains(file.path)) {
            continue;
        }
        const std::filesystem::path path = root / file.path;

        if (const db::BackupRecord* backup = backup_record_for(leaving.backups, file.path)) {
            auto modified = is_modified(path, *backup);
            if (!modified) {
                return std::unexpected(modified.error());
            }
            if (*modified) {
                std::filesystem::path saved = path;
                saved += saved_suffix;
                if (std::rename(path.c_str(), saved.c_str()) != 0) {
                    return failure(core::ErrorCode::FileRenameFailed, saved);
                }
                warnings.emplace_back(core::WarningCode::BackupSavedAsSave,
                                      std::vector<std::string>{file.path});
                continue;
            }
        }

        if (::unlink(path.c_str()) != 0 && errno != ENOENT) {
            return failure(core::ErrorCode::FileRemoveFailed, path);
        }
    }
    return warnings;
}

void remove_empty_directories(const std::filesystem::path& root,
                              std::vector<std::string> directories) {
    // Reverse byte order puts every child before its parent.
    std::ranges::sort(directories, std::greater<>());
    for (const std::string& directory : directories) {
        // rmdir() only removes an empty directory and never follows a symlink.
        ::rmdir((root / directory).c_str());
    }
}

} // namespace kpb::transaction
