// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/build_steps.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <fstream>
#include <iterator>
#include <optional>
#include <utility>

#include <fcntl.h>

#include "build/account_origins.hpp"
#include "build/build_environment.hpp"
#include "build/installed_packages.hpp"
#include "build/package_metadata.hpp"
#include "build/phase_runner.hpp"
#include "build/source_preparation.hpp"
#include "fetch/source_fetcher.hpp"
#include "fs/file_descriptor.hpp"
#include "package/package_file_name.hpp"
#include "package/package_writer.hpp"
#include "package/post_processing.hpp"
#include "recipe/recipe_reader.hpp"

namespace kpb::build {

namespace {

constexpr std::string_view any_architecture = "any";

/// What every step shares.
struct StepContext {
    const BuildStepsRequest& request;
    std::vector<std::string> phase_environment;
    process::OutputCopy output; ///< build.log and the frontend (D132).
};

core::Expected<fs::FileDescriptor> open_log(const BuildDirectory& directory) {
    const std::filesystem::path log = directory.log_file();
    fs::FileDescriptor descriptor(
        ::open(log.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC | O_NOFOLLOW, 0644));
    if (!descriptor.is_open()) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileOpenFailed, {log.string(), std::to_string(errno)}));
    }
    return descriptor;
}

bool runs_check(const recipe::Recipe& recipe, const BuildStepsRequest& request) {
    return request.allow_check && recipe.functions.check &&
           recipe.options.check.value_or(request.settings.default_check);
}

package::PackageOptions resolved_options(const recipe::OptionOverrides& overrides,
                                         const package::PackageOptions& defaults) {
    return {.strip = overrides.strip.value_or(defaults.strip),
            .docs = overrides.docs.value_or(defaults.docs),
            .staticlibs = overrides.staticlibs.value_or(defaults.staticlibs),
            .autodeps = overrides.autodeps.value_or(defaults.autodeps)};
}

core::Expected<void> check_dependencies(const recipe::Recipe& recipe, bool with_check,
                                        InstalledPackages& installed) {
    std::vector<version::Constraint> needed = recipe.depends;
    needed.insert(needed.end(), recipe.makedepends.begin(), recipe.makedepends.end());
    if (with_check) {
        needed.insert(needed.end(), recipe.checkdepends.begin(), recipe.checkdepends.end());
    }
    auto missing = installed.missing(needed);
    if (!missing) {
        return std::unexpected(missing.error());
    }
    if (!missing->empty()) {
        // A name in both depends and makedepends is listed once.
        std::vector<std::string> listed;
        for (std::string& dependency : *missing) {
            if (!std::ranges::contains(listed, dependency)) {
                listed.push_back(std::move(dependency));
            }
        }
        return std::unexpected(
            core::Error(core::ErrorCode::BuildMissingDependencies, std::move(listed)));
    }
    return {};
}

core::Expected<void> prepare_source_directory(const recipe::Recipe& recipe,
                                              const StepContext& context) {
    const BuildStepsRequest& request = context.request;
    const std::filesystem::path recipe_directory = request.directory.recipe();
    auto fetched = fetch::fetch_sources({.sources = recipe.sources,
                                         .recipe_directory = recipe_directory,
                                         .source_cache = request.settings.source_cache,
                                         .download = request.download});
    if (!fetched) {
        return std::unexpected(fetched.error());
    }
    return prepare_sources(*fetched, request.directory.sources());
}

core::Expected<void> run_phases(const recipe::Recipe& recipe, const StepContext& context) {
    const BuildSettings& settings = context.request.settings;
    const std::filesystem::path run_program = settings.libexec_directory / "kpbuild-run";
    const std::filesystem::path recipe_directory = context.request.directory.recipe();
    const PhaseContext phases{.run_program = run_program,
                              .recipe_directory = recipe_directory,
                              .environment = context.phase_environment,
                              .output = context.output};
    const std::array<std::pair<std::string_view, bool>, 4> order = {{
        {"prepare", recipe.functions.prepare},
        {"build", recipe.functions.build},
        {"check", runs_check(recipe, context.request)},
        {"package", true},
    }};
    for (const auto& [phase, runs] : order) {
        if (!runs) {
            continue;
        }
        if (context.request.events.phase_started) {
            context.request.events.phase_started(phase);
        }
        if (auto ran = run_phase(phase, phases); !ran) {
            return ran;
        }
    }
    return {};
}

core::Expected<std::optional<std::string>> read_install_script(const recipe::Recipe& recipe,
                                                               const BuildDirectory& directory) {
    if (!recipe.install) {
        return std::nullopt;
    }
    const std::filesystem::path file = directory.recipe() / *recipe.install;
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileReadFailed, {file.string(), std::to_string(errno)}));
    }
    return std::string{std::istreambuf_iterator<char>(stream), {}};
}

/// D37: a so: dependency that nothing installed provides.
core::Expected<std::vector<core::Warning>>
unprovided_libraries(const package::PostProcessingResult& processed, InstalledPackages& installed) {
    std::vector<core::Warning> warnings;
    for (const std::string& library : processed.library_depends) {
        auto constraint = version::Constraint::parse(library);
        if (!constraint) {
            return std::unexpected(constraint.error());
        }
        auto satisfied = installed.satisfies(*constraint);
        if (!satisfied) {
            return std::unexpected(satisfied.error());
        }
        if (!*satisfied) {
            warnings.emplace_back(core::WarningCode::UnprovidedLibrary,
                                  std::vector<std::string>{library});
        }
    }
    return warnings;
}

core::Expected<BuiltPackage> make_package(const recipe::Recipe& recipe, const StepContext& context,
                                          InstalledPackages& installed) {
    const BuildStepsRequest& request = context.request;
    const std::filesystem::path package_root = request.directory.package_root();
    auto processed = package::post_process(
        {.package_root = package_root,
         .build_directory = request.directory.path(),
         .attributes = recipe.attributes,
         .backups = recipe.backups,
         .architecture_independent = recipe.arch == any_architecture,
         .options = resolved_options(recipe.options, request.settings.default_options)});
    if (!processed) {
        return std::unexpected(processed.error());
    }
    BuiltPackage built{.file = {}, .warnings = std::move(processed->warnings)};

    auto libraries = unprovided_libraries(*processed, installed);
    if (!libraries) {
        return std::unexpected(libraries.error());
    }
    built.warnings.insert(built.warnings.end(), libraries->begin(), libraries->end());
    const auto accounts =
        unknown_account_origins(recipe.attributes, {.system_root = request.settings.system_root,
                                                    .package_root = package_root});
    built.warnings.insert(built.warnings.end(), accounts.begin(), accounts.end());

    const std::int64_t builddate = source_date_epoch(request.caller_environment, request.now);
    auto info = package_info_for({.recipe = recipe,
                                  .processed = *processed,
                                  .builddate = builddate,
                                  .packager = request.settings.packager});
    auto install_script = read_install_script(recipe, request.directory);
    if (!info || !install_script) {
        return std::unexpected(!info ? info.error() : install_script.error());
    }

    built.file = request.directory.path() / package::package_file_name(*info);
    const package::PackageContents contents{.info = *info,
                                            .manifest = processed->manifest,
                                            .install_script = *install_script,
                                            .source_root = package_root};
    if (auto written =
            package::write_package(built.file, contents, request.settings.compression_level);
        !written) {
        return std::unexpected(written.error());
    }
    return built;
}

} // namespace

core::Expected<BuiltPackage> run_build_steps(const BuildStepsRequest& request) {
    auto log = open_log(request.directory);
    if (!log) {
        return std::unexpected(log.error());
    }
    const EnvironmentInputs inputs{.caller = request.caller_environment,
                                   .directory = request.directory,
                                   .settings = request.settings,
                                   .source_date_epoch =
                                       source_date_epoch(request.caller_environment, request.now)};
    const StepContext context{
        .request = request,
        .phase_environment = phase_environment(inputs),
        .output = {.log_file = log->get(), .listener = request.events.output}};

    const std::vector<std::string> environment = recipe_environment(inputs);
    const std::filesystem::path recipe_directory = request.directory.recipe();
    const std::filesystem::path dump_program = request.settings.libexec_directory / "kpbuild-dump";
    auto recipe = recipe::read_recipe({.recipe_directory = recipe_directory,
                                       .dump_program = dump_program,
                                       .environment = environment,
                                       .machine = request.settings.machine,
                                       .output_copy = context.output});
    if (!recipe) {
        return std::unexpected(recipe.error());
    }

    auto installed = InstalledPackages::open(request.settings.system_root);
    if (!installed) {
        return std::unexpected(installed.error());
    }
    return check_dependencies(*recipe, runs_check(*recipe, request), *installed)
        .and_then([&] { return prepare_source_directory(*recipe, context); })
        .and_then([&] { return run_phases(*recipe, context); })
        .and_then([&] { return make_package(*recipe, context, *installed); });
}

} // namespace kpb::build
