// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "core/error.hpp"
#include "fs/root_directory.hpp"
#include "transaction/inspected_package.hpp"

namespace kpb::transaction {

/// A file that a package installs with setuid, setgid or capabilities, listed
/// before the confirmation so that no privilege arrives unseen (D186).
struct PrivilegedFile {
    std::string package;
    std::string path; ///< Package path, without a leading '/'.
    std::optional<std::string> setuid_owner;
    std::optional<std::string> setgid_group;
    std::optional<std::string> caps;
};

/// The privileged files of the packages, in package and manifest order.
[[nodiscard]] std::vector<PrivilegedFile>
privileged_files_of(std::span<const InspectedPackage> packages);

/// Every directory on the way to each privileged file, below the root, must be
/// one only root can change (D205). One that exists keeps its owner and mode
/// (D110), so the disk decides. One still to be created gets them from
/// whichever package of the transaction creates it first, so every package
/// that declares it must declare it so (D206). Each file that fails is a
/// PackagePrivilegedFileUnsafe problem.
[[nodiscard]] std::vector<core::Error>
check_privileged_directories(const fs::RootDirectory& root,
                             std::span<const InspectedPackage> packages,
                             std::span<const PrivilegedFile> files);

} // namespace kpb::transaction
