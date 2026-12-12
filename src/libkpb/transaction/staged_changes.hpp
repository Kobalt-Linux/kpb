// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <sys/types.h>

#include "core/expected.hpp"
#include "fs/file_descriptor.hpp"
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

    /// Setuid, setgid or capabilities of a staged file, given to it by commit()
    /// just before its own rename, so a staged file never carries them while it
    /// waits (D200).
    void defer_privileges(std::string final_path, DeferredPrivileges privileges);

    /// Second phase. First every directory that holds a staged file is checked
    /// to be the one it was in the first phase: if any changed, everything is
    /// discarded, nothing is renamed, and PathChangedDuringTransaction is
    /// returned (D200).
    ///
    /// Then each file in turn, through one descriptor of its directory: the
    /// directory is checked again, the file gets its deferred privileges and
    /// is renamed, and the path is checked once more. If any of that fails, the
    /// file loses its privileges and is deleted through that descriptor, even
    /// if the directory was moved; the files still waiting are deleted, and
    /// files already renamed stay (D111, D200).
    [[nodiscard]] core::Expected<void> commit();

    /// Called with each final path in commit() at the narrowest moment: its
    /// directory opened and checked, its privileges given, just before its
    /// rename. Tests use it to change the disk then.
    void on_each_rename(std::function<void(const std::string&)> observer);

    /// Deletes the staged files and the created directories, deepest first.
    void discard() noexcept;

private:
    /// What identifies a directory on disk, whatever its path.
    struct DirectoryIdentity {
        dev_t device = 0;
        ino_t inode = 0;

        bool operator==(const DirectoryIdentity&) const = default;
    };

    /// Whether `descriptor` is the directory recorded for `directory`.
    [[nodiscard]] bool has_recorded_identity(int descriptor, const std::string& directory) const;
    /// Whether the path `directory` still leads to the directory recorded for it.
    [[nodiscard]] bool path_leads_to_recorded(const std::string& directory) const;
    [[nodiscard]] core::Expected<void> check_directories() const;
    [[nodiscard]] core::Expected<void> rename_one(const std::string& file);
    /// Whether every directory from `directory` (the descriptor of the one that
    /// holds `file`) up to the root can be changed only by root (D206).
    [[nodiscard]] core::Expected<void> root_only_chain(int directory,
                                                       const std::string& file) const;
    /// Opens the staged file, checks it is the one written, and gives it its
    /// privileges. Returns it open, so that they can be taken back.
    [[nodiscard]] core::Expected<fs::FileDescriptor>
    grant_privileges(int directory, const std::string& temporary,
                     const DeferredPrivileges& privileges) const;
    static void revoke_privileges(const fs::FileDescriptor& staged) noexcept;
    void delete_staged_files(std::size_t from) noexcept;

    const fs::RootDirectory* root_;
    std::vector<std::string> created_directories_;
    std::vector<std::string> staged_files_;
    /// The parent directory of each staged file, by its path.
    std::map<std::string, DirectoryIdentity> directories_;
    /// A parent that was already a different directory during the first phase.
    std::optional<std::string> changed_directory_;
    std::map<std::string, DeferredPrivileges> privileges_;
    std::function<void(const std::string&)> before_rename_;
    bool settled_ = false;
};

/// The name of the temporary file of an entry: "<name>.kpb-tmp".
[[nodiscard]] std::string temporary_name_of(const std::string& name);

} // namespace kpb::transaction
