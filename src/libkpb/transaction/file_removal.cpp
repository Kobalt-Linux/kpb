// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/file_removal.hpp"

#include <algorithm>
#include <cerrno>
#include <expected>
#include <optional>
#include <string>
#include <utility>

#include <fcntl.h>
#include <unistd.h>

#include "core/number_parsing.hpp"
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
core::Expected<bool> is_modified(const fs::RootDirectory& root, const std::string& path,
                                 const db::BackupRecord& backup) {
    auto on_disk = hash_of_regular_file(root, path);
    if (!on_disk) {
        return std::unexpected(on_disk.error());
    }
    return on_disk->has_value() && **on_disk != backup.sha256;
}

/// The errno a file error carries as its last parameter, or EIO.
int error_number_of(const core::Error& error) {
    const auto& params = error.params();
    if (!params.empty()) {
        if (const auto number = core::parse_decimal_uint64(params.back())) {
            return static_cast<int>(*number);
        }
    }
    return EIO;
}

/// Removes one file, or keeps a modified backup file as <path>.kpbsave (with
/// the warning that says so). Fails with the errno of what went wrong.
std::expected<std::optional<core::Warning>, int>
remove_one(const fs::RootDirectory& root, const db::FileRecord& file, const LeavingFiles& leaving) {
    auto parent = root.open_parent(file.path, fs::Resolution::NoSymlinks);
    if (!parent) {
        const int error_number = parent.error().value();
        if (error_number == ENOENT || error_number == ENOTDIR) {
            return std::nullopt; // gone with its directory (D117)
        }
        return std::unexpected(error_number); // ELOOP: never through a symlink (D110)
    }
    const int directory = parent->directory.get();

    if (const db::BackupRecord* backup = backup_record_for(leaving.backups, file.path)) {
        auto modified = is_modified(root, file.path, *backup);
        if (!modified) {
            return std::unexpected(error_number_of(modified.error()));
        }
        if (*modified) {
            const std::string saved = parent->name + std::string(saved_suffix);
            if (::renameat(directory, parent->name.c_str(), directory, saved.c_str()) != 0) {
                return std::unexpected(errno);
            }
            return core::Warning(core::WarningCode::BackupSavedAsSave, {file.path});
        }
    }
    if (::unlinkat(directory, parent->name.c_str(), 0) != 0 && errno != ENOENT) {
        return std::unexpected(errno);
    }
    return std::nullopt;
}

} // namespace

std::vector<core::Warning> remove_files(const fs::RootDirectory& root,
                                        const LeavingFiles& leaving) {
    std::vector<core::Warning> warnings;
    for (const db::FileRecord& file : leaving.files) {
        if (leaving.keep.contains(file.path)) {
            continue;
        }
        auto removed = remove_one(root, file, leaving);
        if (!removed) {
            // What cannot be removed stays, and the removal goes on (D191).
            warnings.emplace_back(
                core::WarningCode::FileNotRemoved,
                std::vector<std::string>{file.path, std::to_string(removed.error())});
        } else if (*removed) {
            warnings.push_back(std::move(**removed));
        }
    }
    return warnings;
}

void remove_empty_directories(const fs::RootDirectory& root, std::vector<std::string> directories) {
    // Reverse byte order puts every child before its parent.
    std::ranges::sort(directories, std::greater<>());
    for (const std::string& directory : directories) {
        // Only an empty directory is removed, and never through a symlink.
        if (auto parent = root.open_parent(directory, fs::Resolution::NoSymlinks)) {
            ::unlinkat(parent->directory.get(), parent->name.c_str(), AT_REMOVEDIR);
        }
    }
}

} // namespace kpb::transaction
