// SPDX-License-Identifier: GPL-3.0-or-later
#include "process/command.hpp"

#include <cerrno>
#include <string>
#include <vector>

#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ; // NOLINT(readability-redundant-declaration): POSIX global

namespace kpb::process {

namespace {

std::unexpected<core::Error> failure(core::ErrorCode code, const std::string& program,
                                     const std::string& detail) {
    return std::unexpected(core::Error(code, {program, detail}));
}

} // namespace

core::Expected<void> run_command(std::span<const std::string> arguments) {
    if (arguments.empty()) {
        return failure(core::ErrorCode::ProcessStartFailed, {}, std::to_string(EINVAL));
    }
    const std::string& program = arguments.front();

    // posix_spawnp wants a null-terminated array of mutable C strings.
    std::vector<std::string> storage(arguments.begin(), arguments.end());
    std::vector<char*> argv;
    argv.reserve(storage.size() + 1);
    for (std::string& argument : storage) {
        argv.push_back(argument.data());
    }
    argv.push_back(nullptr);

    pid_t child = 0;
    const int spawned =
        ::posix_spawnp(&child, program.c_str(), nullptr, nullptr, argv.data(), environ);
    if (spawned != 0) {
        return failure(core::ErrorCode::ProcessStartFailed, program, std::to_string(spawned));
    }

    int status = 0;
    while (::waitpid(child, &status, 0) < 0) {
        if (errno != EINTR) {
            return failure(core::ErrorCode::ProcessFailed, program, std::to_string(errno));
        }
    }
    if (WIFSIGNALED(status)) {
        return failure(core::ErrorCode::ProcessKilled, program, std::to_string(WTERMSIG(status)));
    }
    if (WEXITSTATUS(status) != 0) {
        return failure(core::ErrorCode::ProcessFailed, program,
                       std::to_string(WEXITSTATUS(status)));
    }
    return {};
}

} // namespace kpb::process
