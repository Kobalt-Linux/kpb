// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "accounts/account_files.hpp"
#include "core/warning.hpp"
#include "fs/file_descriptor.hpp"
#include "fs/root_directory.hpp"
#include "package/payload_sink.hpp"
#include "transaction/backup_decision.hpp"
#include "transaction/staged_changes.hpp"

namespace kpb::transaction {

/// What the stager needs to know about the package it extracts.
struct StagingContext {
    std::string package; ///< Name, for errors.
    const fs::RootDirectory& root;
    /// Account files after step 7, to resolve owner and group names.
    const accounts::AccountFiles& accounts;
    /// The decision for each backup path of the package (D113).
    std::map<std::string, BackupAction, std::less<>> backup_actions;
};

/// The first phase of the extraction (D111): receives a package's payload and
/// writes every file and symlink as "<path>.kpb-tmp", with owner and mode
/// already applied, recording everything in StagedChanges. Setuid, setgid and
/// capabilities are left to StagedChanges::commit() (D200).
///
/// Missing directories are created at once with their owner and mode. Existing
/// ones are left as they are, with a warning if they differ (D110). A backup
/// path is written as decided: over the file, as <path>.kpbnew, or not at all.
///
/// Every entry is written through the directory that holds it, opened from the
/// root without crossing a symlink, at the moment of writing (D110, D181).
class PackageStager final : public package::PayloadSink {
public:
    PackageStager(StagingContext context, StagedChanges& changes);

    [[nodiscard]] core::Expected<void> add_directory(const package::ManifestEntry& entry) override;
    [[nodiscard]] core::Expected<void> add_symlink(const package::ManifestEntry& entry) override;
    [[nodiscard]] core::Expected<void> begin_file(const package::ManifestEntry& entry) override;
    [[nodiscard]] core::Expected<void> write_file_data(std::span<const std::uint8_t> data) override;
    [[nodiscard]] core::Expected<void> end_file(const package::ManifestEntry& entry) override;

    [[nodiscard]] std::vector<core::Warning> take_warnings();

private:
    struct Ownership {
        uid_t uid;
        gid_t gid;
    };

    [[nodiscard]] core::Expected<Ownership> ownership_of(const package::ManifestEntry& entry) const;
    [[nodiscard]] BackupAction backup_action_for(const std::string& path) const;
    [[nodiscard]] core::Expected<fs::ParentDirectory> parent_of(const std::string& path) const;

    StagingContext context_;
    StagedChanges& changes_;
    fs::FileDescriptor current_file_;
    std::string current_temporary_; ///< Relative to the root, for messages.
    std::string current_final_;     ///< Where the current file goes in the second phase.
    std::vector<core::Warning> warnings_;
};

} // namespace kpb::transaction
