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
#include "process/output_pump.hpp"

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

/// The pipes that replace the child's standard streams, if any.
struct ChildPipes {
    const Pipe* input = nullptr;
    const Pipe* output = nullptr; ///< Standard output, collected.
    const Pipe* logged = nullptr; ///< Standard error, and output if not collected.
};

/// The child side. Only async-signal-safe calls from here to execve().
[[noreturn]] void run_child(const ProcessOptions& options, ExecArguments& prepared,
                            ChildPipes pipes, int error_report) {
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
    if (options.detached && ::setsid() < 0) {
        report(errno);
    }
    if (pipes.input != nullptr && ::dup2(pipes.input->read_end.get(), STDIN_FILENO) < 0) {
        report(errno);
    }
    if (pipes.input == nullptr && options.detached) {
        const int nothing = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        if (nothing < 0 || ::dup2(nothing, STDIN_FILENO) < 0) {
            report(errno);
        }
    }
    if (pipes.logged != nullptr && (::dup2(pipes.logged->write_end.get(), STDERR_FILENO) < 0 ||
                                    ::dup2(pipes.logged->write_end.get(), STDOUT_FILENO) < 0)) {
        report(errno);
    }
    if (pipes.output != nullptr && ::dup2(pipes.output->write_end.get(), STDOUT_FILENO) < 0) {
        report(errno);
    }
    // Close-on-exec rather than closed: `error_report` must work until execve().
    if (::close_range(STDERR_FILENO + 1, ~0U, CLOSE_RANGE_CLOEXEC) != 0) {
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

/// The output a parent drains, collected text included. Without pipes to
/// drain, nothing is read and the text stays empty.
core::Expected<std::string> drain(const std::optional<Pipe>& collected,
                                  const std::optional<Pipe>& logged, const ProcessOptions& options,
                                  const std::string& program) {
    if (!collected && !logged) {
        return std::string{};
    }
    const auto text = pump_output({.collected = collected ? collected->read_end.get() : -1,
                                   .logged = logged ? logged->read_end.get() : -1,
                                   .copy = options.output_copy ? &*options.output_copy : nullptr});
    if (!text) {
        return failure(core::ErrorCode::ProcessFailed, program, errno);
    }
    return *text;
}

/// The pipes of the child's standard streams; each one only when it is used.
struct StreamPipes {
    std::optional<Pipe> input;
    std::optional<Pipe> collected;
    std::optional<Pipe> logged;
};

/// The parent's side after fork(): closes the child's ends of the pipes, so
/// that reads see end-of-file, and feeds standard input if there is one.
void finish_parent_setup(Pipe& errors, StreamPipes& streams, const ProcessOptions& options) {
    errors.write_end = fs::FileDescriptor();
    for (std::optional<Pipe>* output : {&streams.collected, &streams.logged}) {
        if (*output) {
            (*output)->write_end = fs::FileDescriptor();
        }
    }
    if (streams.input) {
        streams.input->read_end = fs::FileDescriptor();
        feed_input(streams.input->write_end.get(),
                   options.standard_input.value_or(std::string_view{}));
        streams.input->write_end = fs::FileDescriptor();
    }
}

/// Runs the program; with `output`, its standard output is collected there.
core::Expected<void> run(const ProcessOptions& options, std::string* output) {
    const bool drained = output != nullptr || options.output_copy.has_value();
    // Feeding input while draining output could block both sides.
    if (options.arguments.empty() || (drained && options.standard_input)) {
        return failure(core::ErrorCode::ProcessStartFailed, {}, EINVAL);
    }
    const std::string& program = options.arguments.front();

    ExecArguments prepared = prepare(options);
    auto errors = make_pipe();
    StreamPipes streams{
        .input = options.standard_input ? make_pipe() : std::nullopt,
        .collected = output != nullptr ? make_pipe() : std::nullopt,
        .logged = options.output_copy ? make_pipe() : std::nullopt,
    };
    if (!errors || (options.standard_input && !streams.input) ||
        (output != nullptr && !streams.collected) || (options.output_copy && !streams.logged)) {
        return failure(core::ErrorCode::ProcessStartFailed, program, errno);
    }

    const pid_t child = ::fork();
    if (child < 0) {
        return failure(core::ErrorCode::ProcessStartFailed, program, errno);
    }
    if (child == 0) {
        run_child(options, prepared,
                  {.input = streams.input ? &*streams.input : nullptr,
                   .output = streams.collected ? &*streams.collected : nullptr,
                   .logged = streams.logged ? &*streams.logged : nullptr},
                  errors->write_end.get());
    }

    finish_parent_setup(*errors, streams, options);

    int child_error = 0;
    const ssize_t reported = ::read(errors->read_end.get(), &child_error, sizeof(child_error));
    if (std::cmp_equal(reported, sizeof(child_error))) {
        [[maybe_unused]] const auto ended = wait_for(child, program);
        return failure(core::ErrorCode::ProcessStartFailed, program, child_error);
    }

    auto text = drain(streams.collected, streams.logged, options, program);
    auto ended = wait_for(child, program);
    if (options.detached) {
        // The child led its own process group; what is left of it goes (D184).
        ::kill(-child, SIGKILL);
    }
    if (!ended) {
        return ended;
    }
    if (!text) {
        return std::unexpected(text.error());
    }
    if (output != nullptr) {
        *output = std::move(*text);
    }
    return {};
}

} // namespace

core::Expected<void> run_process(const ProcessOptions& options) {
    return run(options, nullptr);
}

core::Expected<std::string> run_process_for_output(const ProcessOptions& options) {
    std::string output;
    if (auto ran = run(options, &output); !ran) {
        return std::unexpected(ran.error());
    }
    return output;
}

} // namespace kpb::process
