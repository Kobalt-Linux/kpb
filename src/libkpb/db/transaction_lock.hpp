// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/expected.hpp"
#include "db/database_directory.hpp"
#include "fs/file_descriptor.hpp"

namespace kpb::db {

/// The global transaction lock: an exclusive flock() on db.lck
/// (docs/spec/banco-local.md).
///
/// The kernel releases it when the process dies, so a crash never leaves a stale
/// lock behind. Holding a TransactionLock is required to open the database for
/// writing. Move-only; the lock is released on destruction.
class TransactionLock {
public:
    /// Takes the lock on <directory>/db.lck without waiting. Fails with LockBusy
    /// if another process holds it. The lock file is created if needed and always
    /// left with mode 0600, so that no other user can hold it (D182).
    [[nodiscard]] static core::Expected<TransactionLock>
    acquire(const DatabaseDirectory& directory);

private:
    explicit TransactionLock(fs::FileDescriptor descriptor) noexcept;

    fs::FileDescriptor descriptor_;
};

} // namespace kpb::db
