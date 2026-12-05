// SPDX-License-Identifier: GPL-3.0-or-later
#include "process/user_switch.hpp"

#include <array>
#include <cerrno>
#include <string>
#include <vector>

#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include "fs/file_descriptor.hpp"

namespace kpb::process {

namespace {

/// Exit statuses of the child, besides success.
constexpr int drop_failed_status = 125;
constexpr int work_failed_status = 126;

constexpr std::string_view program_label = "kpb (build user)";

/// Gives up every privilege; false (with errno) if any step fails.
bool drop_privileges(const UserIds& user) noexcept {
    return ::setgroups(0, nullptr) == 0 && ::setresgid(user.gid, user.gid, user.gid) == 0 &&
           ::setresuid(user.uid, user.uid, user.uid) == 0 &&
           ::prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) == 0 &&
           // Root must be gone for good.
           (user.uid == 0 || ::setuid(0) != 0);
}

bool write_all(int descriptor, std::string_view data) noexcept {
    while (!data.empty()) {
        const ssize_t written = ::write(descriptor, data.data(), data.size());
        if (written < 0 && errno == EINTR) {
            continue;
        }
        if (written <= 0) {
            return false;
        }
        data.remove_prefix(static_cast<std::size_t>(written));
    }
    return true;
}

/// The write ends the child reports through.
struct ChildPipes {
    int result; ///< What `work` returned.
    int error;  ///< errno of a failed privilege drop.
};

[[noreturn]] void run_child(const UserIds& user, const std::function<std::string()>& work,
                            ChildPipes pipes) {
    if (!drop_privileges(user)) {
        const int error_number = errno;
        [[maybe_unused]] const auto written =
            ::write(pipes.error, &error_number, sizeof(error_number));
        ::_exit(drop_failed_status);
    }
    ::close(pipes.error);
    try {
        const bool sent = write_all(pipes.result, work());
        ::_exit(sent ? 0 : work_failed_status);
    } catch (...) {
        ::_exit(work_failed_status);
    }
}

std::string read_all(int descriptor) {
    std::string text;
    std::array<char, 65536> buffer{};
    while (true) {
        const ssize_t got = ::read(descriptor, buffer.data(), buffer.size());
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got <= 0) {
            return text;
        }
        text.append(buffer.data(), static_cast<std::size_t>(got));
    }
}

/// Waits for the child; `drop_errors` tells why a privilege drop failed.
core::Expected<void> wait_for(pid_t child, const fs::FileDescriptor& drop_errors) {
    int status = 0;
    while (::waitpid(child, &status, 0) < 0) {
        if (errno != EINTR) {
            return std::unexpected(core::Error(core::ErrorCode::ProcessFailed,
                                               {std::string(program_label), std::to_string(errno)}));
        }
    }
    if (WIFSIGNALED(status)) {
        return std::unexpected(core::Error(core::ErrorCode::ProcessKilled,
                                           {std::string(program_label),
                                            std::to_string(WTERMSIG(status))}));
    }
    if (WEXITSTATUS(status) == drop_failed_status) {
        int drop_error = 0;
        [[maybe_unused]] const auto reported =
            ::read(drop_errors.get(), &drop_error, sizeof(drop_error));
        return std::unexpected(
            core::Error(core::ErrorCode::PrivilegeDropFailed, {std::to_string(drop_error)}));
    }
    if (WEXITSTATUS(status) != 0) {
        return std::unexpected(core::Error(core::ErrorCode::ProcessFailed,
                                           {std::string(program_label),
                                            std::to_string(WEXITSTATUS(status))}));
    }
    return {};
}

} // namespace

std::optional<UserIds> find_user(std::string_view name) {
    const std::string user(name);
    long size = ::sysconf(_SC_GETPW_R_SIZE_MAX);
    std::vector<char> buffer(size > 0 ? static_cast<std::size_t>(size) : 16384);
    passwd entry{};
    passwd* found = nullptr;
    if (::getpwnam_r(user.c_str(), &entry, buffer.data(), buffer.size(), &found) != 0 ||
        found == nullptr) {
        return std::nullopt;
    }
    return UserIds{.uid = found->pw_uid, .gid = found->pw_gid};
}

core::Expected<std::string> run_as_user(const UserIds& user,
                                        const std::function<std::string()>& work) {
    std::array<int, 2> results{};
    std::array<int, 2> errors{};
    if (::pipe2(results.data(), O_CLOEXEC) != 0) {
        return std::unexpected(
            core::Error(core::ErrorCode::PrivilegeDropFailed, {std::to_string(errno)}));
    }
    const fs::FileDescriptor result_read(results[0]);
    fs::FileDescriptor result_write(results[1]);
    if (::pipe2(errors.data(), O_CLOEXEC) != 0) {
        return std::unexpected(
            core::Error(core::ErrorCode::PrivilegeDropFailed, {std::to_string(errno)}));
    }
    const fs::FileDescriptor error_read(errors[0]);
    fs::FileDescriptor error_write(errors[1]);

    const pid_t child = ::fork();
    if (child < 0) {
        return std::unexpected(
            core::Error(core::ErrorCode::PrivilegeDropFailed, {std::to_string(errno)}));
    }
    if (child == 0) {
        run_child(user, work, {.result = result_write.get(), .error = error_write.get()});
    }

    result_write = fs::FileDescriptor();
    error_write = fs::FileDescriptor();
    std::string output = read_all(result_read.get());
    if (auto ended = wait_for(child, error_read); !ended) {
        return std::unexpected(ended.error());
    }
    return output;
}

} // namespace kpb::process
