// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/transaction_lock.hpp"

#include <cerrno>
#include <string>
#include <utility>

#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>

namespace kpb::db {

namespace {

constexpr mode_t lock_file_mode = 0600;

std::unexpected<core::Error> lock_failed(const std::filesystem::path& lock_file, int error_number) {
    return std::unexpected(core::Error(core::ErrorCode::LockFailed,
                                       {lock_file.string(), std::to_string(error_number)}));
}

} // namespace

TransactionLock::TransactionLock(fs::FileDescriptor descriptor) noexcept
    : descriptor_(std::move(descriptor)) {}

core::Expected<TransactionLock> TransactionLock::acquire(const DatabaseDirectory& directory) {
    const std::filesystem::path shown = directory.file("db.lck").shown;
    fs::FileDescriptor descriptor(::openat(directory.descriptor().get(), "db.lck",
                                           O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC,
                                           lock_file_mode));
    // A lock file from an older KPB may still be readable by everyone (D12).
    if (!descriptor.is_open() || ::fchmod(descriptor.get(), lock_file_mode) != 0) {
        return lock_failed(shown, errno);
    }
    if (::flock(descriptor.get(), LOCK_EX | LOCK_NB) != 0) {
        if (errno == EWOULDBLOCK) {
            return std::unexpected(core::Error(core::ErrorCode::LockBusy, {shown.string()}));
        }
        return lock_failed(shown, errno);
    }
    return TransactionLock(std::move(descriptor));
}

} // namespace kpb::db
