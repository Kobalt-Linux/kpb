// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "build/build_directory.hpp"
#include "build/build_events.hpp"
#include "build/build_settings.hpp"
#include "core/expected.hpp"
#include "core/warning.hpp"
#include "fetch/downloader.hpp"

namespace kpb::build {

/// One build inside a <builddir> that already holds the recipe copy.
struct BuildStepsRequest {
    const BuildDirectory& directory;
    const BuildSettings& settings;
    /// The caller's environment: PATH, LANG/LC_* and SOURCE_DATE_EPOCH.
    std::span<const std::string> caller_environment;
    const fetch::Downloader& download;
    const BuildEvents& events;
    bool allow_check = true; ///< False with --nocheck.
    std::int64_t now = 0;    ///< Start of the build, in seconds since the epoch.
};

/// A package written inside the <builddir>.
struct BuiltPackage {
    std::filesystem::path file;
    std::vector<core::Warning> warnings;
};

/// The part of a build that runs without privileges (docs/spec/kpbuild.md,
/// step 2; D48), with every output of bash in <builddir>/build.log (D132):
///
/// 1. reads the KPBUILD;
/// 2. checks that depends, makedepends and, if check() runs, checkdepends are
///    installed (D130), or fails with BuildMissingDependencies listing them all;
/// 3. fetches the sources and fills $srcdir (D124, D126);
/// 4. runs prepare(), build(), check() and package();
/// 5. post-processes $pkgdir and writes the package.
[[nodiscard]] core::Expected<BuiltPackage> run_build_steps(const BuildStepsRequest& request);

} // namespace kpb::build
