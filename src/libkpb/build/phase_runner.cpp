// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/phase_runner.hpp"

#include <array>

#include "process/process_runner.hpp"
#include "recipe/recipe_reader.hpp"

namespace kpb::build {

namespace {

constexpr std::string_view bash = "/usr/bin/bash";

} // namespace

core::Expected<void> run_phase(std::string_view phase, const PhaseContext& context) {
    const std::array<std::string, 4> arguments = {std::string(bash), context.run_program.string(),
                                                  std::string(recipe::recipe_file_name),
                                                  std::string(phase)};
    const process::ProcessOptions options{.arguments = arguments,
                                          .root = std::nullopt,
                                          .working_directory = context.recipe_directory,
                                          .environment = context.environment,
                                          .standard_input = std::nullopt,
                                          .detached = true,
                                          .output_copy = context.output};
    auto ran = process::run_process(options);
    if (!ran && ran.error().code() == core::ErrorCode::ProcessFailed) {
        return std::unexpected(
            core::Error(core::ErrorCode::BuildPhaseFailed, {std::string(phase)}));
    }
    return ran;
}

} // namespace kpb::build
