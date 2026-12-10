// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include "core/expected.hpp"
#include "process/output_copy.hpp"

namespace kpb::build {

/// How to run the phases of one build.
struct PhaseContext {
    const std::filesystem::path& run_program; ///< kpbuild-run.
    const std::filesystem::path& recipe_directory;
    std::span<const std::string> environment; ///< From phase_environment().
    const process::OutputCopy& output;        ///< build.log and the frontend (D132).
};

/// Runs one phase function through kpbuild-run, with its output in the log
/// and given to the frontend. Fails with BuildPhaseFailed if the phase fails,
/// or with the process errors if bash cannot run.
[[nodiscard]] core::Expected<void> run_phase(std::string_view phase, const PhaseContext& context);

} // namespace kpb::build
