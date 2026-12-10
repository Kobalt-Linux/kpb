// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

#include "core/expected.hpp"
#include "fs/root_directory.hpp"

namespace kpb::transaction {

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
    /// written to its "<final_path>.kpb-tmp", so that a partial one is cleaned up too.
    void add_staged_file(std::string final_path);

    /// Second phase: renames every staged file to its final path, in order. If one
    /// fails, the rest are deleted and FileRenameFailed is returned; files already
    /// renamed stay (D111).
    [[nodiscard]] core::Expected<void> commit();

    /// Deletes the staged files and the created directories, deepest first.
    void discard() noexcept;

private:
    void delete_staged_files(std::size_t from) noexcept;

    const fs::RootDirectory* root_;
    std::vector<std::string> created_directories_;
    std::vector<std::string> staged_files_;
    bool settled_ = false;
};

/// The name of the temporary file of an entry: "<name>.kpb-tmp".
[[nodiscard]] std::string temporary_name_of(const std::string& name);

} // namespace kpb::transaction
