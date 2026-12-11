// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/build_command.hpp"

#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include <unistd.h>

#include "build/recipe_build.hpp"
#include "commands/install_command.hpp"
#include "escaped_output.hpp"
#include "fetch/curl_downloader.hpp"
#include "i18n/translation.hpp"
#include "install_paths.hpp"
#include "settings_loader.hpp"
#include "terminal.hpp"

extern char** environ; // NOLINT(readability-redundant-declaration): not in every header.

namespace kpb::cli {

namespace {

std::vector<std::string> caller_environment() {
    std::vector<std::string> variables;
    for (char** entry = environ; *entry != nullptr; ++entry) {
        variables.emplace_back(*entry);
    }
    return variables;
}

std::filesystem::path recipe_directory(const Invocation& invocation) {
    std::error_code error;
    const std::filesystem::path given = invocation.arguments.empty()
                                            ? std::filesystem::path(".")
                                            : std::filesystem::path(invocation.arguments.front());
    std::filesystem::path absolute = std::filesystem::absolute(given, error);
    return error ? given : absolute.lexically_normal();
}

/// The frontend side of the build events (D156): phase names on standard
/// error, the output of bash on standard output, escaped (D202). As root these
/// run in the build's child process, so the output is flushed as it comes.
build::BuildEvents terminal_events() {
    // Shared by both callbacks: what a phase left cut is written before the next.
    auto output = std::make_shared<EscapedOutput>(std::cout);
    return {
        .phase_started =
            [output](std::string_view phase) {
                output->flush();
                print_message(i18n::fill(i18n::tr("==> {0}()"), {{std::string(phase)}}));
            },
        .output = [output](std::string_view data) { output->write(data); },
    };
}

void note_kept(const std::optional<std::filesystem::path>& directory) {
    if (directory) {
        print_message(
            i18n::fill(i18n::tr("The build directory was kept: {0}"), {{directory->string()}}));
    }
}

ExitStatus install_built(const Invocation& invocation, const std::filesystem::path& package) {
    transaction::InstallOptions options;
    options.root = invocation.global.root; // --root is only for --install (D130)
    options.files = {package};
    options.reason = db::InstallReason::Explicit;
    options.break_deps = invocation.has("--break-deps");
    options.command = invocation.command_text;
    return install_files(std::move(options), invocation.global.yes);
}

} // namespace

ExitStatus run_build(const Invocation& invocation) {
    if (invocation.has("--install") && ::geteuid() != 0) {
        print_error(i18n::tr("--install needs root"));
        return ExitStatus::Failure;
    }
    const auto settings = load_build_settings(
        {.system_directory = config_directory, .general_file = invocation.global.config},
        current_identity());
    if (!settings) {
        print_error(settings.error());
        return exit_status_for(settings.error());
    }

    const std::filesystem::path directory = recipe_directory(invocation);
    const std::vector<std::string> environment = caller_environment();
    const fetch::Downloader download = fetch::curl_downloader();
    const build::BuildEvents events = terminal_events();
    const auto outcome = build::build_recipe({.recipe_directory = directory,
                                              .settings = *settings,
                                              .caller_environment = environment,
                                              .download = download,
                                              .events = events,
                                              .run_check = !invocation.has("--nocheck"),
                                              .keep_directory = invocation.has("--keep"),
                                              .clean_on_failure = invocation.has("--clean")});
    if (!outcome) {
        print_error(outcome.error().error);
        note_kept(outcome.error().kept_directory);
        return exit_status_for(outcome.error().error);
    }
    print_warnings(outcome->warnings);
    print_message(i18n::fill(i18n::tr("Package: {0}"), {{outcome->package.string()}}));
    print_message(i18n::fill(i18n::tr("Build log: {0}"), {{outcome->log.string()}}));
    note_kept(outcome->kept_directory);

    if (invocation.has("--install")) {
        return install_built(invocation, outcome->package);
    }
    return ExitStatus::Success;
}

} // namespace kpb::cli
