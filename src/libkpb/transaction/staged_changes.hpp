// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <vector>

#include "core/expected.hpp"

namespace kpb::transaction {

/// What the first phase of the extraction left on disk (D111): directories it
/// created and files waiting as .kpb-tmp for their rename().
///
/// Nothing is final until commit(). discard(), also run by the destructor for
/// whatever was not committed, puts the disk back as it was. Move-only.
class StagedChanges {
public:
    StagedChanges() = default;
    ~StagedChanges();

    StagedChanges(const StagedChanges&) = delete;
    StagedChanges& operator=(const StagedChanges&) = delete;
    StagedChanges(StagedChanges&& other) noexcept;
    StagedChanges& operator=(StagedChanges&&) = delete;

    void add_created_directory(std::filesystem::path directory);

    /// Records a temporary file before anything is written to it, so that a
    /// partial one is cleaned up too.
    void add_staged_file(std::filesystem::path temporary, std::filesystem::path final_path);

    /// Second phase: renames every staged file to its final path, in order. If one
    /// fails, the rest are deleted and FileRenameFailed is returned; files already
    /// renamed stay (D111).
    [[nodiscard]] core::Expected<void> commit();

    /// Deletes the staged files and the created directories, deepest first.
    void discard() noexcept;

private:
    struct StagedFile {
        std::filesystem::path temporary;
        std::filesystem::path final_path;
    };

    void delete_staged_files(std::size_t from) noexcept;

    std::vector<std::filesystem::path> created_directories_;
    std::vector<StagedFile> staged_files_;
    bool settled_ = false;
};

} // namespace kpb::transaction
