// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/recipe_reader.hpp"

#include <array>

#include "process/process_runner.hpp"
#include "recipe/dump_parser.hpp"
#include "recipe/recipe_validation.hpp"

namespace kpb::recipe {

namespace {

constexpr std::string_view bash = "/usr/bin/bash";

core::Expected<std::string> run_dump(const RecipeReadRequest& request) {
    const std::array<std::string, 3> arguments = {std::string(bash), request.dump_program.string(),
                                                  std::string(recipe_file_name)};
    const process::ProcessOptions options{.arguments = arguments,
                                          .root = std::nullopt,
                                          .working_directory = request.recipe_directory,
                                          .environment = request.environment,
                                          .standard_input = std::nullopt,
                                          .detached = true,
                                          .output_copy = request.output_copy};
    auto output = process::run_process_for_output(options);
    if (!output && output.error().code() == core::ErrorCode::ProcessFailed) {
        return std::unexpected(
            core::Error(core::ErrorCode::RecipeSourceFailed,
                        {(request.recipe_directory / recipe_file_name).string()}));
    }
    return output;
}

} // namespace

core::Expected<Recipe> read_recipe(const RecipeReadRequest& request) {
    return run_dump(request).and_then(parse_recipe_dump).and_then([&](const RecipeDump& dump) {
        return validate_recipe(
            dump, {.recipe_directory = request.recipe_directory, .machine = request.machine});
    });
}

} // namespace kpb::recipe
