// SPDX-License-Identifier: GPL-3.0-or-later
#include <array>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <thread>

#include <catch2/catch_test_macros.hpp>
#include <unistd.h>

#include "process/process_runner.hpp"
#include "process/user_switch.hpp"

using kpb::process::find_user;
using kpb::process::run_as_user;

namespace {

/// The build user of the root tests (see tests/integration/build).
constexpr std::string_view build_user = "kpb";

/// The value of a "Key:" line of /proc/<pid>/status, or "".
std::string status_field(const std::filesystem::path& process, std::string_view key) {
    std::ifstream status(process / "status");
    std::string line;
    while (std::getline(status, line)) {
        if (line.starts_with(key)) {
            return line.substr(key.size());
        }
    }
    return {};
}

/// Live processes (not zombies) named `name` whose real UID is `uid`.
int live_processes(uid_t uid, std::string_view name) {
    int found = 0;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator("/proc", error)) {
        const std::string uids = status_field(entry.path(), "Uid:");
        const bool matches = status_field(entry.path(), "Name:\t") == name && !uids.empty() &&
                             std::stoul(uids) == uid &&
                             !status_field(entry.path(), "State:\t").starts_with('Z');
        found += matches ? 1 : 0;
    }
    return found;
}

/// SIGKILL is delivered asynchronously: waits a moment for the processes to go.
int live_processes_after_a_moment(uid_t uid, std::string_view name) {
    for (int attempt = 0; attempt < 50 && live_processes(uid, name) > 0; ++attempt) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return live_processes(uid, name);
}

/// The work of a hostile build: a process that escapes its process group and
/// session. Says whether it ran in a PID namespace of its own.
std::string leave_a_process_behind() {
    const std::array<std::string, 3> command = {"/bin/sh", "-c",
                                                "setsid sleep 300 </dev/null >/dev/null 2>&1 &"};
    const auto started = kpb::process::run_process({.arguments = command,
                                                    .root = std::nullopt,
                                                    .working_directory = "/",
                                                    .environment = {},
                                                    .standard_input = std::nullopt,
                                                    .detached = false,
                                                    .output_copy = std::nullopt});
    // NSpid lists one PID per namespace level: two mean a namespace of its own.
    const std::string levels = status_field("/proc/self", "NSpid:\t");
    return std::string(started ? "started " : "failed ") +
           (levels.contains('\t') ? "namespace" : "no-namespace");
}

/// How the work must say it ran: container/inside.sh runs the test with and
/// without CAP_SYS_ADMIN and says which way it expects. Anything, if not said.
std::string_view expected_ending() {
    const char* expected = std::getenv("KPB_TEST_EXPECT_PID_NAMESPACE");
    if (expected == nullptr) {
        return {};
    }
    return std::string_view(expected) == "1" ? " namespace" : "no-namespace";
}

} // namespace

TEST_CASE("nothing a build leaves behind survives it (D184)", "[integration][leftovers]") {
    const auto found = find_user(build_user);
    if (!found) {
        SKIP("needs the user kpb of the development container");
    }
    const kpb::process::UserIds user = found.value_or(kpb::process::UserIds{});
    REQUIRE(live_processes(user.uid, "sleep") == 0);

    const std::string ran = run_as_user(user, leave_a_process_behind).value();
    REQUIRE(ran.starts_with("started"));
    CHECK(live_processes_after_a_moment(user.uid, "sleep") == 0);

    CHECK(ran.ends_with(expected_ending()));
}
