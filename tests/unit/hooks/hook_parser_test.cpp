// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_parser.hpp"

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::core::ErrorCode;
using kpb::hooks::Hook;
using kpb::hooks::HookOperation;
using kpb::hooks::HookTiming;
using kpb::hooks::HookTriggerType;
using kpb::hooks::parse_hook;

namespace {

// The example of docs/spec/hooks.md.
constexpr std::string_view ldconfig = "[Trigger]\n"
                                      "Type = Path\n"
                                      "Operation = Install\n"
                                      "Operation = Upgrade\n"
                                      "Operation = Remove\n"
                                      "Target = usr/lib/*.so*\n"
                                      "\n"
                                      "[Action]\n"
                                      "Description = Atualizando o cache de bibliotecas...\n"
                                      "When = PostTransaction\n"
                                      "Exec = /usr/bin/ldconfig\n";

Hook parse(std::string_view text) {
    return parse_hook({.file_name = "30-ldconfig.hook", .text = text}).value();
}

ErrorCode error_of(std::string_view text) {
    const auto hook = parse_hook({.file_name = "test.hook", .text = text});
    REQUIRE_FALSE(hook);
    return hook.error().code();
}

std::string with_action(std::string_view action) {
    return "[Trigger]\nType = Package\nOperation = Install\nTarget = foo\n[Action]\n" +
           std::string(action);
}

} // namespace

TEST_CASE("the specification example is read", "[hooks]") {
    const Hook hook = parse(ldconfig);
    CHECK(hook.name == "30-ldconfig.hook");
    REQUIRE(hook.triggers.size() == 1);
    CHECK(hook.triggers[0].type == HookTriggerType::Path);
    CHECK(hook.triggers[0].operations ==
          std::vector{HookOperation::Install, HookOperation::Upgrade, HookOperation::Remove});
    CHECK(hook.triggers[0].targets == std::vector<std::string>{"usr/lib/*.so*"});
    CHECK(hook.description == "Atualizando o cache de bibliotecas...");
    CHECK(hook.timing == HookTiming::PostTransaction);
    CHECK(hook.command == std::vector<std::string>{"/usr/bin/ldconfig"});
    CHECK_FALSE(hook.abort_on_fail);
}

TEST_CASE("comments, blanks and spaces around '=' are tolerated (D100)", "[hooks]") {
    const Hook hook =
        parse(with_action("# a comment\n   \nWhen=PreTransaction\nExec   =   /bin/x  -y\n"
                          "Depends = a\nDepends = b\nAbortOnFail\nNeedsTargets\n"));
    CHECK(hook.timing == HookTiming::PreTransaction);
    CHECK(hook.command == std::vector<std::string>{"/bin/x", "-y"});
    CHECK(hook.depends == std::vector<std::string>{"a", "b"});
    CHECK(hook.abort_on_fail);
    CHECK(hook.needs_targets);
}

TEST_CASE("several triggers are kept", "[hooks]") {
    const Hook hook = parse("[Trigger]\nType = Path\nOperation = Install\nTarget = a\n"
                            "[Trigger]\nType = Package\nOperation = Remove\nTarget = b\n"
                            "[Action]\nWhen = PostTransaction\nExec = /bin/x\n");
    CHECK(hook.triggers.size() == 2);
}

TEST_CASE("unknown sections and keys make the hook invalid (D100)", "[hooks]") {
    CHECK(error_of("[Trigger]\n[Other]\n") == ErrorCode::HookInvalidLine);
    CHECK(error_of(with_action("When = PostTransaction\nExec = /bin/x\nColor = red\n")) ==
          ErrorCode::HookInvalidField);
    CHECK(error_of(with_action("When = PostTransaction\nExec = /bin/x\nSomething\n")) ==
          ErrorCode::HookInvalidField);
    CHECK(error_of(with_action("when = PostTransaction\nExec = /bin/x\n")) ==
          ErrorCode::HookInvalidField);
    CHECK(error_of("Type = Path\n") == ErrorCode::HookInvalidLine);
}

TEST_CASE("values are checked", "[hooks]") {
    CHECK(error_of("[Trigger]\nType = File\n") == ErrorCode::HookInvalidField);
    CHECK(error_of("[Trigger]\nOperation = Delete\n") == ErrorCode::HookInvalidField);
    CHECK(error_of(with_action("When = Later\nExec = /bin/x\n")) == ErrorCode::HookInvalidField);
    CHECK(error_of(with_action("When = PostTransaction\nExec = ldconfig\n")) ==
          ErrorCode::HookInvalidField);
    CHECK(error_of(with_action("When = PostTransaction\nExec = /bin/x \"open\n")) ==
          ErrorCode::HookInvalidField);
    CHECK(error_of(with_action("When = PostTransaction\nWhen = PreTransaction\nExec = /bin/x\n")) ==
          ErrorCode::HookInvalidField);
}

TEST_CASE("required sections and keys are enforced (D100)", "[hooks]") {
    CHECK(error_of("[Action]\nWhen = PostTransaction\nExec = /bin/x\n") ==
          ErrorCode::HookMissingField);
    CHECK(error_of("[Trigger]\nOperation = Install\nTarget = a\n[Action]\n"
                   "When = PostTransaction\nExec = /bin/x\n") == ErrorCode::HookMissingField);
    CHECK(error_of("[Trigger]\nType = Path\nTarget = a\n[Action]\n"
                   "When = PostTransaction\nExec = /bin/x\n") == ErrorCode::HookMissingField);
    CHECK(error_of("[Trigger]\nType = Path\nOperation = Install\n[Action]\n"
                   "When = PostTransaction\nExec = /bin/x\n") == ErrorCode::HookMissingField);
    CHECK(error_of("[Trigger]\nType = Path\nOperation = Install\nTarget = a\n") ==
          ErrorCode::HookMissingField);
    CHECK(error_of(with_action("Exec = /bin/x\n")) == ErrorCode::HookMissingField);
    CHECK(error_of(with_action("When = PostTransaction\n")) == ErrorCode::HookMissingField);
}

TEST_CASE("a second trigger without Type is caught", "[hooks]") {
    CHECK(error_of("[Trigger]\nType = Path\nOperation = Install\nTarget = a\n"
                   "[Trigger]\nOperation = Install\nTarget = b\n"
                   "[Action]\nWhen = PostTransaction\nExec = /bin/x\n") ==
          ErrorCode::HookMissingField);
}

TEST_CASE("AbortOnFail is only for PreTransaction (D100)", "[hooks]") {
    const auto hook =
        parse_hook({.file_name = "x.hook",
                    .text = with_action("When = PostTransaction\nExec = /bin/x\nAbortOnFail\n")});
    REQUIRE_FALSE(hook);
    CHECK(hook.error().code() == ErrorCode::HookInvalidField);
    CHECK(hook.error().params() == std::vector<std::string>{"x.hook", "8", "AbortOnFail"});
}
