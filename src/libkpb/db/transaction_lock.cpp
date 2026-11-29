// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/transaction_lock.hpp"

#include <cerrno>
#include <string>
#include <utility>

#include <fcntl.h>
#include <sys/file.h>

namespace kpb::db {

namespace {

constexpr mode_t lock_file_mode = 0644;

std::unexpected<core::Error> lock_failed(const std::filesystem::path& lock_file, int error_number) {
    return std::unexpected(core::Error(core::ErrorCode::LockFailed,
                                       {lock_file.string(), std::to_string(error_number)}));
}

} // namespace

TransactionLock::TransactionLock(fs::FileDescriptor descriptor) noexcept
    : descriptor_(std::move(descriptor)) {}

core::Expected<TransactionLock> TransactionLock::acquire(const std::filesystem::path& lock_file) {
    fs::FileDescriptor descriptor(
        ::open(lock_file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, lock_file_mode));
    if (!descriptor.is_open()) {
        return lock_failed(lock_file, errno);
    }

    if (::flock(descriptor.get(), LOCK_EX | LOCK_NB) != 0) {
        if (errno == EWOULDBLOCK) {
            return std::unexpected(core::Error(core::ErrorCode::LockBusy, {lock_file.string()}));
        }
        return lock_failed(lock_file, errno);
    }

    return TransactionLock(std::move(descriptor));
}

} // namespace kpb::db
