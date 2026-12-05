// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <vector>

#include "core/warning.hpp"
#include "package/path_attributes.hpp"

namespace kpb::build {

/// Where the accounts named in `attrs` may come from (D32).
struct AccountSources {
    /// The system that builds: its usr/lib/sysusers.d holds the core accounts
    /// and those of every installed package, direct dependencies included.
    const std::filesystem::path& system_root;
    /// $pkgdir: the package's own usr/lib/sysusers.d.
    const std::filesystem::path& package_root;
};

/// Warns (UnknownAccountOrigin) about each owner or group of `attrs` that is
/// neither root nor declared in one of the sysusers.d directories (D32). It is
/// only a warning: installation checks again (D15). Files that cannot be read
/// or parsed declare nothing here; installation reports them.
[[nodiscard]] std::vector<core::Warning>
unknown_account_origins(std::span<const package::PathAttributes> attributes,
                        const AccountSources& sources);

} // namespace kpb::build
