// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "core/expected.hpp"
#include "core/warning.hpp"
#include "db/database.hpp"
#include "db/transaction_lock.hpp"
#include "fs/root_directory.hpp"

namespace kpb::transaction {

/// The lock and the database of a root, held for a whole transaction (step 1).
/// Move-only; the lock is released on destruction.
class TransactionSession {
public:
    /// Creates <root>/var/lib/kpb if needed (D78), takes the lock without waiting
    /// (LockBusy), and opens the database for writing. Transactions still running
    /// and hooks still pending were interrupted: each one becomes a warning and is
    /// marked failed, so it is reported once (D18, D30, D118).
    [[nodiscard]] static core::Expected<TransactionSession> open(const std::filesystem::path& root);

    [[nodiscard]] db::Database& database() noexcept;
    /// The root, held open: every path below it is reached through it (D181).
    [[nodiscard]] const fs::RootDirectory& root() const noexcept;

    /// The warnings of open(), handed over once.
    [[nodiscard]] std::vector<core::Warning> take_warnings();

    /// The current Unix time, as transactions record it.
    [[nodiscard]] static std::int64_t now();

private:
    TransactionSession(fs::RootDirectory root, db::TransactionLock lock, db::Database database,
                       std::vector<core::Warning> warnings) noexcept;

    fs::RootDirectory root_;
    db::TransactionLock lock_; // declared before the database, so it is released after it
    db::Database database_;
    std::vector<core::Warning> warnings_;
};

} // namespace kpb::transaction
