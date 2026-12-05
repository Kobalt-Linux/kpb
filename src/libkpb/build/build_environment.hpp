// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "build/build_directory.hpp"
#include "build/build_settings.hpp"

namespace kpb::build {

/// What the environments of a build are made of.
struct EnvironmentInputs {
    /// The environment of whoever called the build, as "NAME=value" entries:
    /// only PATH and LANG/LC_* are taken from it.
    std::span<const std::string> caller;
    const BuildDirectory& directory;
    const BuildSettings& settings;
    std::int64_t source_date_epoch;
};

/// The environment of kpbuild-dump (D120): PATH, LANG/LC_*, CARCH and startdir.
[[nodiscard]] std::vector<std::string> recipe_environment(const EnvironmentInputs& inputs);

/// The environment of the phases (docs/spec/kpbuild.md): the one of the recipe
/// plus srcdir, pkgdir, HOME, the compiler flags and SOURCE_DATE_EPOCH.
[[nodiscard]] std::vector<std::string> phase_environment(const EnvironmentInputs& inputs);

/// SOURCE_DATE_EPOCH of the caller when it is a valid number, otherwise
/// `now` (D129).
[[nodiscard]] std::int64_t source_date_epoch(std::span<const std::string> caller,
                                             std::int64_t now);

} // namespace kpb::build
