// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "hooks/hook.hpp"
#include "hooks/hook_outcome.hpp"

namespace kpb::hooks {

/// Where and with what hooks run.
struct HookRunContext {
    std::filesystem::path root = "/";
    /// Names of the installed packages, for Depends (D103).
    std::span<const std::string> installed_packages;
};

struct HookRunResult {
    HookOutcome outcome = HookOutcome::Ran;
    std::vector<core::Warning> warnings;
};

/// Runs one hook that fired (docs/spec/hooks.md, D56):
///
/// - skipped, without a warning, if a package in Depends is not installed;
/// - skipped with a warning if its executable does not exist in the root;
/// - otherwise run without a shell, with a clean environment
///   (PATH=/usr/bin:/usr/sbin), working directory "/", in a chroot when the root
///   is not "/", and with the targets on standard input if it asks for them.
///
/// A failure is an error only for a PreTransaction hook with AbortOnFail; any
/// other failure is a warning.
[[nodiscard]] core::Expected<HookRunResult>
run_hook(const Hook& hook, std::span<const std::string> targets, const HookRunContext& context);

} // namespace kpb::hooks
