// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_runner.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "hooks/hook_parser.hpp"
#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::core::WarningCode;
using kpb::hooks::Hook;
using kpb::hooks::HookOutcome;
using kpb::hooks::HookRunContext;
using kpb::hooks::run_hook;

namespace {

/// A hook running a shell command, with the given extra [Action] lines.
Hook shell_hook(const std::string& script, const std::string& timing = "PostTransaction",
                const std::string& extra = "") {
    const std::string text = "[Trigger]\nType = Package\nOperation = Install\nTarget = *\n"
                             "[Action]\nWhen = " +
                             timing + "\nExec = /bin/sh -c \"" + script + "\"\n" + extra;
    return kpb::hooks::parse_hook({.file_name = "test.hook", .text = text}).value();
}

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

const std::array<std::string, 2>& installed_packages() {
    static const std::array<std::string, 2> installed = {"glibc", "fontconfig"};
    return installed;
}

HookRunContext system_root() {
    return {.root = "/", .installed_packages = installed_packages(), .started = {}};
}

} // namespace

TEST_CASE("a hook runs with its targets on standard input", "[hooks]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::string out = (directory.path() / "targets").string();
    const Hook hook = shell_hook("while read -r line; do echo $line; done > " + out,
                                 "PostTransaction", "NeedsTargets\n");
    const std::vector<std::string> targets = {"usr/lib/a.so", "usr/lib/b.so"};

    const auto result = run_hook(hook, targets, system_root());
    REQUIRE(result);
    CHECK(result->outcome == HookOutcome::Ran);
    CHECK(read(out) == "usr/lib/a.so\nusr/lib/b.so\n");
}

TEST_CASE("hooks get a clean environment and run from /", "[hooks]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::string out = (directory.path() / "env").string();
    const Hook hook =
        shell_hook("pwd > " + out + "; echo $PATH >> " + out + "; echo x$HOME >> " + out);
    REQUIRE(run_hook(hook, {}, system_root()));
    CHECK(read(out) == "/\n/usr/bin:/usr/sbin\nx\n");
}

TEST_CASE("a hook whose Depends is not installed is skipped quietly", "[hooks]") {
    const Hook hook =
        shell_hook("exit 1", "PostTransaction", "Depends = glibc\nDepends = missing\n");
    const auto result = run_hook(hook, {}, system_root());
    REQUIRE(result);
    CHECK(result->outcome == HookOutcome::SkippedDependency);
    CHECK(result->warnings.empty());
}

TEST_CASE("a hook whose program is missing is skipped with a warning", "[hooks]") {
    const Hook hook = kpb::hooks::parse_hook(
                          {.file_name = "x.hook",
                           .text = "[Trigger]\nType = Package\nOperation = Install\nTarget = *\n"
                                   "[Action]\nWhen = PostTransaction\nExec = /kpb/no/such/tool\n"})
                          .value();
    const auto result = run_hook(hook, {}, system_root());
    REQUIRE(result);
    CHECK(result->outcome == HookOutcome::SkippedExecutable);
    CHECK(result->warnings.at(0).code() == WarningCode::HookExecutableMissing);
}

TEST_CASE("a failing hook is only a warning, unless it aborts (D17, D56)", "[hooks]") {
    const auto post = run_hook(shell_hook("exit 3"), {}, system_root());
    REQUIRE(post);
    CHECK(post->outcome == HookOutcome::Failed);
    CHECK(post->warnings.at(0).code() == WarningCode::HookFailed);

    const auto pre = run_hook(shell_hook("exit 3", "PreTransaction"), {}, system_root());
    REQUIRE(pre);
    CHECK(pre->outcome == HookOutcome::Failed);

    const auto aborting =
        run_hook(shell_hook("exit 3", "PreTransaction", "AbortOnFail\n"), {}, system_root());
    REQUIRE_FALSE(aborting);
    CHECK(aborting.error().code() == ErrorCode::HookFailed);
}

TEST_CASE("the program is looked up inside the root", "[hooks]") {
    const kpb::tests::TemporaryDirectory root;
    // /bin/sh exists on the host but not inside this empty root.
    const auto result = run_hook(shell_hook("true"), {},
                                 HookRunContext{.root = root.path(),
                                                .installed_packages = installed_packages(),
                                                .started = {}});
    REQUIRE(result);
    CHECK(result->outcome == HookOutcome::SkippedExecutable);
}

TEST_CASE("the frontend is told when a hook starts, not when it is skipped (D177)", "[hooks]") {
    std::vector<std::string> started;
    HookRunContext context = system_root();
    context.started = [&](const Hook& hook) { started.push_back(hook.name); };

    REQUIRE(run_hook(shell_hook("true"), {}, context));
    REQUIRE(run_hook(shell_hook("true", "PostTransaction", "Depends = missing\n"), {}, context));
    CHECK(started == std::vector<std::string>{"test.hook"});
}
