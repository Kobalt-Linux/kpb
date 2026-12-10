// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/account_files_lock.hpp"

#include <cerrno>
#include <string>
#include <thread>
#include <utility>

#include <fcntl.h>

namespace kpb::accounts {

namespace {

constexpr std::chrono::milliseconds retry_interval{100};

bool try_lock(int descriptor) noexcept {
    struct flock lock{};
    lock.l_type = F_WRLCK;
    lock.l_whence = SEEK_SET;
    return ::fcntl(descriptor, F_SETLK, &lock) == 0;
}

} // namespace

AccountFilesLock::AccountFilesLock(fs::FileDescriptor descriptor) noexcept
    : descriptor_(std::move(descriptor)) {}

core::Expected<AccountFilesLock> AccountFilesLock::acquire(const fs::RootDirectory& root,
                                                           std::chrono::milliseconds timeout) {
    constexpr std::string_view relative = "etc/.pwd.lock";
    const std::filesystem::path lock_file = root.shown(relative);
    auto opened =
        root.open_below(relative, O_WRONLY | O_CREAT | O_NOFOLLOW, fs::Resolution::InRoot, 0600);
    if (!opened) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileOpenFailed,
                        {lock_file.string(), std::to_string(opened.error().value())}));
    }
    fs::FileDescriptor descriptor = std::move(*opened);

    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!try_lock(descriptor.get())) {
        if (errno != EACCES && errno != EAGAIN) {
            return std::unexpected(core::Error(core::ErrorCode::FileOpenFailed,
                                               {lock_file.string(), std::to_string(errno)}));
        }
        if (std::chrono::steady_clock::now() >= deadline) {
            return std::unexpected(
                core::Error(core::ErrorCode::AccountsLockTimeout, {lock_file.string()}));
        }
        std::this_thread::sleep_for(retry_interval);
    }
    return AccountFilesLock(std::move(descriptor));
}

} // namespace kpb::accounts
