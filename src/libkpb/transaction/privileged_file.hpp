// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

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

} // namespace kpb::transaction
