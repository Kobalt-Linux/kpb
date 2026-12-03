// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_matching.hpp"

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "hooks/hook_parser.hpp"

using kpb::hooks::Hook;
using kpb::hooks::HookOperation;
using kpb::hooks::match_hook;
using kpb::hooks::PackageChange;
using Targets = std::vector<std::string>;

namespace {

Hook hook_with(const std::string& trigger) {
    return kpb::hooks::parse_hook({.file_name = "test.hook",
                                   .text = "[Trigger]\n" + trigger +
                                           "[Action]\nWhen = PostTransaction\nExec = /bin/x\n"})
        .value();
}

PackageChange change(HookOperation operation, std::string package, std::vector<std::string> paths) {
    PackageChange result;
    result.operation = operation;
    result.package = std::move(package);
    result.paths = std::move(paths);
    return result;
}

} // namespace

TEST_CASE("paths are matched and returned sorted", "[hooks]") {
    const Hook hook = hook_with("Type = Path\nOperation = Install\nTarget = usr/lib/*.so*\n");
    const std::vector changes = {
        change(HookOperation::Install, "zlib", {"usr/lib/libz.so.1", "usr/include/zlib.h"}),
        change(HookOperation::Install, "acl", {"usr/lib/libacl.so.1"}),
    };
    CHECK(match_hook(hook, changes) == Targets{"usr/lib/libacl.so.1", "usr/lib/libz.so.1"});
}

TEST_CASE("'*' crosses directories (D102)", "[hooks]") {
    const Hook hook = hook_with("Type = Path\nOperation = Install\nTarget = usr/lib/*.so*\n");
    const std::vector changes = {
        change(HookOperation::Install, "x", {"usr/lib/x86_64/libfoo.so.1"})};
    CHECK(match_hook(hook, changes) == Targets{"usr/lib/x86_64/libfoo.so.1"});
}

TEST_CASE("the last matching pattern decides, '!' excludes (D102)", "[hooks]") {
    const Hook hook = hook_with("Type = Path\nOperation = Install\nTarget = usr/lib/*\n"
                                "Target = !usr/lib/debug/*\n");
    const std::vector changes = {
        change(HookOperation::Install, "x", {"usr/lib/a.so", "usr/lib/debug/a.so.debug"})};
    CHECK(match_hook(hook, changes) == Targets{"usr/lib/a.so"});

    const Hook reincluded = hook_with("Type = Path\nOperation = Install\nTarget = usr/lib/*\n"
                                      "Target = !usr/lib/debug/*\nTarget = usr/lib/debug/keep\n");
    const std::vector more = {change(HookOperation::Install, "x", {"usr/lib/debug/keep"})};
    CHECK(match_hook(reincluded, more) == Targets{"usr/lib/debug/keep"});
}

TEST_CASE("the operation has to match too", "[hooks]") {
    const Hook hook = hook_with("Type = Path\nOperation = Remove\nTarget = usr/lib/*\n");
    const std::vector changes = {change(HookOperation::Install, "x", {"usr/lib/a.so"})};
    CHECK_FALSE(match_hook(hook, changes));
}

TEST_CASE("package triggers match package names", "[hooks]") {
    const Hook hook = hook_with("Type = Package\nOperation = Upgrade\nTarget = linux*\n");
    const std::vector changes = {change(HookOperation::Upgrade, "linux-lts", {"boot/vmlinuz"}),
                                 change(HookOperation::Upgrade, "zlib", {})};
    CHECK(match_hook(hook, changes) == Targets{"linux-lts"});
}

TEST_CASE("any trigger firing is enough", "[hooks]") {
    const Hook hook = hook_with("Type = Package\nOperation = Install\nTarget = never\n"
                                "[Trigger]\nType = Path\nOperation = Install\nTarget = etc/*\n");
    const std::vector changes = {change(HookOperation::Install, "x", {"etc/x.conf"})};
    CHECK(match_hook(hook, changes) == Targets{"etc/x.conf"});
}
