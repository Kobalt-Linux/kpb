// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/expected.hpp"
#include "db/database.hpp"

namespace kpb::db {

/// One SQL transaction (BEGIN IMMEDIATE ... COMMIT).
///
/// Every change a KPB transaction makes to the database goes into a single SQL
/// transaction (docs/spec/banco-local.md). If commit() is not reached, the
/// destructor rolls everything back. Move-only.
class SqlTransaction {
public:
    [[nodiscard]] static core::Expected<SqlTransaction> begin(Database& database);

    ~SqlTransaction();

    SqlTransaction(const SqlTransaction&) = delete;
    SqlTransaction& operator=(const SqlTransaction&) = delete;
    SqlTransaction(SqlTransaction&& other) noexcept;
    SqlTransaction& operator=(SqlTransaction&&) = delete;

    [[nodiscard]] core::Expected<void> commit();

private:
    explicit SqlTransaction(Database& database) noexcept;

    Database* database_; // not owned; null once committed or moved from
};

} // namespace kpb::db
