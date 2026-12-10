// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <vector>

#include <sys/types.h>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "hooks/hook.hpp"

namespace kpb::hooks {

/// How hooks are loaded from a root.
struct HookLoadOptions {
    std::filesystem::path root = "/";
    /// The owner hook files and directories must have: root (D56). Tests that do
    /// not run as root pass their own UID.
    uid_t trusted_owner = 0;
    /// True before a transaction: an invalid hook was already installed, so the
    /// transaction must not start. False when reloading after the extraction: an
    /// invalid hook arrived with the transaction and is only reported (D56).
    bool invalid_is_error = true;
};

struct LoadedHooks {
    std::vector<Hook> hooks; ///< Ordered by file name.
    std::vector<core::Warning> warnings;
};

/// Loads the hooks of <root>/usr/share/kpb/hooks and <root>/etc/kpb/hooks
/// (docs/spec/hooks.md):
///
/// - only *.hook files are read; a file in /etc replaces the one with the same
///   name in /usr/share, and a symlink to /dev/null disables it;
/// - a file or directory not owned by the trusted owner, or writable by group or
///   others, is ignored with a warning (D56), and so is a hook directory with
///   such a directory anywhere above it, up to the root (D183);
/// - a hook file is never a symlink, other than the one that disables it (D183);
/// - everything is reached inside the root only (D181).
[[nodiscard]] core::Expected<LoadedHooks> load_hooks(const HookLoadOptions& options);

} // namespace kpb::hooks
