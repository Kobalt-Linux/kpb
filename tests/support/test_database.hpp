// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>

#include "db/database.hpp"
#include "db/transaction_lock.hpp"
#include "temporary_directory.hpp"

namespace kpb::tests {

/// A writable, freshly created database on a temporary root, with the
/// transaction lock held for as long as the object lives.
class TestDatabase {
public:
    TestDatabase();

    [[nodiscard]] db::Database& database() noexcept;

    /// Reads one integer straight from the database file, bypassing the code
    /// under test.
    [[nodiscard]] std::int64_t query(const std::string& sql) const;

private:
    TemporaryDirectory root_;
    db::TransactionLock lock_;
    db::Database database_;
};

} // namespace kpb::tests
