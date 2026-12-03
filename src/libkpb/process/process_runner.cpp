// SPDX-License-Identifier: GPL-3.0-or-later
#include "process/process_runner.hpp"

#include <array>
#include <cerrno>
#include <csignal>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>

#include "fs/file_descriptor.hpp"

namespace kpb::process {

namespace {

/// Exit status of a child that could not run the program at all.
constexpr int start_failure_status = 127;

std::unexpected<core::Error> failure(core::ErrorCode code, const std::string& program, int value) {
    return std::unexpected(core::Error(code, {program, std::to_string(value)}));
}

/// argv and envp as execve(2) wants them. Built before fork(), because the child
/// may only call async-signal-safe functions.
struct ExecArguments {
    std::vector<std::string> storage_arguments;
    std::vector<std::string> storage_environment;
    std::vector<char*> argv;
    std::vector<char*> envp;
};

ExecArguments prepare(const ProcessOptions& options) {
    ExecArguments prepared{
        .storage_arguments = {options.arguments.begin(), options.arguments.end()},
        .storage_environment = {options.environment.begin(), options.environment.end()},
        .argv = {},
        .envp = {}};
    for (std::string& argument : prepared.storage_arguments) {
        prepared.argv.push_back(argument.data());
    }
    prepared.argv.push_back(nullptr);
    for (std::string& entry : prepared.storage_environment) {
        prepared.envp.push_back(entry.data());
    }
    prepared.envp.push_back(nullptr);
    return prepared;
}

struct Pipe {
    fs::FileDescriptor read_end;
    fs::FileDescriptor write_end;
};

std::optional<Pipe> make_pipe() {
    std::array<int, 2> ends{};
    if (::pipe2(ends.data(), O_CLOEXEC) != 0) {
        return std::nullopt;
    }
    return Pipe{.read_end = fs::FileDescriptor(ends[0]), .write_end = fs::FileDescriptor(ends[1])};
}

/// The child side. Only async-signal-safe calls from here to execve().
[[noreturn]] void run_child(const ProcessOptions& options, ExecArguments& prepared,
                            const Pipe* input, int error_report) {
    const auto report = [error_report](int error_number) {
        [[maybe_unused]] const auto written =
            ::write(error_report, &error_number, sizeof(error_number));
        ::_exit(start_failure_status);
    };

    if (options.root && ::chroot(options.root->c_str()) != 0) {
        report(errno);
    }
    if (::chdir(options.working_directory.c_str()) != 0) {
        report(errno);
    }
    if (input != nullptr && ::dup2(input->read_end.get(), STDIN_FILENO) < 0) {
        report(errno);
    }
    ::execve(prepared.argv.front(), prepared.argv.data(), prepared.envp.data());
    report(errno);
    ::_exit(start_failure_status); // not reached; report() never returns
}

/// Writes all of `data`. SIGPIPE is blocked for this thread only, so a program
/// that exits without reading cannot kill KPB; any pending SIGPIPE is consumed.
void feed_input(int descriptor, std::string_view data) {
    sigset_t pipe_signal;
    sigset_t previous;
    sigemptyset(&pipe_signal);
    sigaddset(&pipe_signal, SIGPIPE);
    ::pthread_sigmask(SIG_BLOCK, &pipe_signal, &previous);

    while (!data.empty()) {
        const ssize_t written = ::write(descriptor, data.data(), data.size());
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            break; // EPIPE: the program does not want the rest
        }
        data.remove_prefix(static_cast<std::size_t>(written));
    }

    const timespec no_wait{};
    while (::sigtimedwait(&pipe_signal, nullptr, &no_wait) > 0) {
    }
    ::pthread_sigmask(SIG_SETMASK, &previous, nullptr);
}

core::Expected<void> wait_for(pid_t child, const std::string& program) {
    int status = 0;
    while (::waitpid(child, &status, 0) < 0) {
        if (errno != EINTR) {
            return failure(core::ErrorCode::ProcessFailed, program, errno);
        }
    }
    if (WIFSIGNALED(status)) {
        return failure(core::ErrorCode::ProcessKilled, program, WTERMSIG(status));
    }
    if (WEXITSTATUS(status) != 0) {
        return failure(core::ErrorCode::ProcessFailed, program, WEXITSTATUS(status));
    }
    return {};
}

} // namespace

core::Expected<void> run_process(const ProcessOptions& options) {
    if (options.arguments.empty()) {
        return failure(core::ErrorCode::ProcessStartFailed, {}, EINVAL);
    }
    const std::string& program = options.arguments.front();

    ExecArguments prepared = prepare(options);
    auto errors = make_pipe();
    std::optional<Pipe> input = options.standard_input ? make_pipe() : std::nullopt;
    if (!errors || (options.standard_input && !input)) {
        return failure(core::ErrorCode::ProcessStartFailed, program, errno);
    }

    const pid_t child = ::fork();
    if (child < 0) {
        return failure(core::ErrorCode::ProcessStartFailed, program, errno);
    }
    if (child == 0) {
        run_child(options, prepared, input ? &*input : nullptr, errors->write_end.get());
    }

    // Parent: close the child's ends so that reads see end-of-file.
    errors->write_end = fs::FileDescriptor();
    if (input) {
        input->read_end = fs::FileDescriptor();
        feed_input(input->write_end.get(), *options.standard_input);
        input->write_end = fs::FileDescriptor();
    }

    int child_error = 0;
    const ssize_t reported = ::read(errors->read_end.get(), &child_error, sizeof(child_error));
    if (std::cmp_equal(reported, sizeof(child_error))) {
        [[maybe_unused]] const auto ended = wait_for(child, program);
        return failure(core::ErrorCode::ProcessStartFailed, program, child_error);
    }
    return wait_for(child, program);
}

} // namespace kpb::process
