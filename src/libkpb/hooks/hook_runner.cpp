// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_runner.hpp"

#include <algorithm>
#include <optional>
#include <system_error>
#include <vector>

#include "process/process_runner.hpp"
#include "process/system_environment.hpp"

namespace kpb::hooks {

namespace {

bool is_system_root(const std::filesystem::path& root) {
    return root.lexically_normal() == "/";
}

bool dependencies_installed(const Hook& hook, std::span<const std::string> installed) {
    return std::ranges::all_of(hook.depends, [&](const std::string& package) {
        return std::ranges::find(installed, package) != installed.end();
    });
}

/// Exec as seen from inside the root.
bool executable_exists(const Hook& hook, const std::filesystem::path& root) {
    const std::filesystem::path program =
        root / std::filesystem::path(hook.command.front()).relative_path();
    std::error_code error;
    return std::filesystem::is_regular_file(program, error);
}

std::string one_per_line(std::span<const std::string> targets) {
    std::string text;
    for (const std::string& target : targets) {
        text += target;
        text += '\n';
    }
    return text;
}

} // namespace

core::Expected<HookRunResult> run_hook(const Hook& hook, std::span<const std::string> targets,
                                       const HookRunContext& context) {
    HookRunResult result;
    if (!dependencies_installed(hook, context.installed_packages)) {
        result.outcome = HookOutcome::SkippedDependency;
        return result;
    }
    if (!executable_exists(hook, context.root)) {
        result.outcome = HookOutcome::SkippedExecutable;
        result.warnings.emplace_back(core::WarningCode::HookExecutableMissing,
                                     std::vector<std::string>{hook.name, hook.command.front()});
        return result;
    }

    if (context.started) {
        context.started(hook);
    }
    const std::vector<std::string> environment = process::system_environment();
    const std::string input = hook.needs_targets ? one_per_line(targets) : std::string{};
    const process::ProcessOptions options{
        .arguments = hook.command,
        .root = is_system_root(context.root) ? std::nullopt
                                             : std::optional<std::filesystem::path>(context.root),
        .working_directory = "/",
        .environment = environment,
        .standard_input =
            hook.needs_targets ? std::optional<std::string_view>(input) : std::nullopt,
        .output_copy = std::nullopt};

    if (process::run_process(options)) {
        return result;
    }
    if (hook.timing == HookTiming::PreTransaction && hook.abort_on_fail) {
        return std::unexpected(core::Error(core::ErrorCode::HookFailed, {hook.name}));
    }
    result.outcome = HookOutcome::Failed;
    result.warnings.emplace_back(core::WarningCode::HookFailed,
                                 std::vector<std::string>{hook.name});
    return result;
}

} // namespace kpb::hooks
