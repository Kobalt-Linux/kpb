// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "package/manifest_entry.hpp"
#include "package/package_info.hpp"

namespace kpb::transaction {

/// A usr/lib/sysusers.d/*.conf file found in a package.
struct SysusersConfig {
    std::string path; ///< Package path.
    std::string text;
};

/// A package file read completely and found valid (step 2, D105): metadata
/// checked, every hash confirmed, and the sysusers.d files kept for steps 5 and 7.
struct InspectedPackage {
    std::filesystem::path file;
    package::PackageInfo info;
    std::vector<package::ManifestEntry> manifest;
    std::optional<std::string> install_script;
    std::vector<SysusersConfig> sysusers;
};

} // namespace kpb::transaction
