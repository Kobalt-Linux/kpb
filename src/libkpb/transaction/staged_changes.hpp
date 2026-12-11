// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <sys/types.h>

#include "core/expected.hpp"
#include "fs/root_directory.hpp"

namespace kpb::transaction {

/// The privileges of a staged file, applied only in the second phase (D200).
struct DeferredPrivileges {
    mode_t mode = 0;                        ///< The final mode, setuid and setgid included.
    std::vector<std::uint8_t> capabilities; ///< security.capability value; empty for none.
    ino_t inode = 0;                        ///< Of the staged file, checked before applying.
};

/// What the first phase of the extraction left on disk (D111): directories it
/// created and files waiting as "<path>.kpb-tmp" for their rename().
///
/// Paths are relative to the root, and every change goes through the directory
/// that holds the entry, opened without crossing a symlink (D110, D181).
///
/// Nothing is final until commit(). discard(), also run by the destructor for
/// whatever was not committed, puts the disk back as it was. Move-only.
class StagedChanges {
public:
    explicit StagedChanges(const fs::RootDirectory& root) noexcept;
    ~StagedChanges();

    StagedChanges(const StagedChanges&) = delete;
    StagedChanges& operator=(const StagedChanges&) = delete;
    StagedChanges(StagedChanges&& other) noexcept;
    StagedChanges& operator=(StagedChanges&&) = delete;

    void add_created_directory(std::string directory);

    /// Records the file that will be renamed to `final_path` before anything is
    /// written to its "<final_path>.kpb-tmp", so that a partial one is cleaned up
    /// too. `parent` is the directory that holds it, whose identity is checked
    /// again before the renames (D200).
    void add_staged_file(std::string final_path, const fs::ParentDirectory& parent);

    /// Setuid, setgid or capabilities of a staged file, applied by commit() after
    /// the check, so a file left behind never carries them (D200).
    void defer_privileges(std::string final_path, DeferredPrivileges privileges);

    /// Second phase. First every directory that holds a staged file is checked
    /// to be the one it was in the first phase: if any changed, everything is
    /// discarded, nothing is renamed, and PathChangedDuringTransaction is
    /// returned (D200). Then the deferred privileges are applied, and every
    /// staged file is renamed to its final path, in order. If a rename fails, the
    /// rest are deleted and FileRenameFailed is returned; files already renamed
    /// stay (D111).
    [[nodiscard]] core::Expected<void> commit();

    /// Deletes the staged files and the created directories, deepest first.
    void discard() noexcept;

private:
    /// What identifies a directory on disk, whatever its path.
    struct DirectoryIdentity {
        dev_t device = 0;
        ino_t inode = 0;

        bool operator==(const DirectoryIdentity&) const = default;
    };

    [[nodiscard]] core::Expected<void> check_directories() const;
    [[nodiscard]] core::Expected<void> apply_privileges() const;
    [[nodiscard]] core::Expected<void> rename_all();
    void delete_staged_files(std::size_t from) noexcept;

    const fs::RootDirectory* root_;
    std::vector<std::string> created_directories_;
    std::vector<std::string> staged_files_;
    /// The parent directory of each staged file, by its path.
    std::map<std::string, DirectoryIdentity> directories_;
    /// A parent that was already a different directory during the first phase.
    std::optional<std::string> changed_directory_;
    std::map<std::string, DeferredPrivileges> privileges_;
    bool settled_ = false;
};

/// The name of the temporary file of an entry: "<name>.kpb-tmp".
[[nodiscard]] std::string temporary_name_of(const std::string& name);

} // namespace kpb::transaction
