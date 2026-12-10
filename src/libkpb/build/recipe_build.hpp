// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "build/build_events.hpp"
#include "build/build_settings.hpp"
#include "core/error.hpp"
#include "core/warning.hpp"
#include "fetch/downloader.hpp"

namespace kpb::build {

/// One `kpb build` (docs/arquitetura.md, 2.2 and 2.4).
struct BuildRequest {
    const std::filesystem::path& recipe_directory;
    const BuildSettings& settings;
    /// The caller's environment: PATH, LANG/LC_* and SOURCE_DATE_EPOCH.
    std::span<const std::string> caller_environment;
    const fetch::Downloader& download;
    const BuildEvents& events;
    bool run_check = true;         ///< False with --nocheck.
    bool keep_directory = false;   ///< --keep: keep the <builddir> after success.
    bool clean_on_failure = false; ///< --clean: remove it even after a failure.
};

/// A successful build.
struct BuildOutcome {
    std::filesystem::path package; ///< In PKGDEST.
    std::filesystem::path log;     ///< Next to the package.
    std::vector<core::Warning> warnings;
    /// Set when --keep kept the <builddir>.
    std::optional<std::filesystem::path> kept_directory;
};

/// A failed build, with the <builddir> kept for inspection unless --clean.
struct BuildFailure {
    core::Error error;
    std::optional<std::filesystem::path> kept_directory;
};

/// Builds the package of a recipe directory:
///
/// 1. creates the <builddir> and copies the recipe into it (D14, D33, D131);
///    as root, gives both to the build user, together with SRCDEST (D48);
/// 2. runs the build steps (run_build_steps()), as root in a child process
///    that has given up its privileges for good (docs/arquitetura.md, 2.2);
/// 3. validates the package as an installation would read it and delivers it,
///    with its log, to PKGDEST (D35);
/// 4. removes the <builddir> on success and keeps it on failure, unless
///    --keep or --clean says otherwise.
///
/// As root, a missing build user is BuildUserMissing.
[[nodiscard]] std::expected<BuildOutcome, BuildFailure> build_recipe(const BuildRequest& request);

} // namespace kpb::build
