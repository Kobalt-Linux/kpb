// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/sql_transaction.hpp"

#include <utility>

namespace kpb::db {

SqlTransaction::SqlTransaction(Database& database) noexcept : database_(&database) {}

SqlTransaction::SqlTransaction(SqlTransaction&& other) noexcept
    : database_(std::exchange(other.database_, nullptr)) {}

core::Expected<SqlTransaction> SqlTransaction::begin(Database& database) {
    if (auto begun = database.connection_.execute("BEGIN IMMEDIATE"); !begun) {
        return std::unexpected(begun.error());
    }
    return SqlTransaction(database);
}

SqlTransaction::~SqlTransaction() {
    if (database_ != nullptr) {
        // Nothing can be reported from a destructor; the caller already has the
        // error that kept it from committing.
        [[maybe_unused]] const auto rolled_back = database_->connection_.execute("ROLLBACK");
    }
}

core::Expected<void> SqlTransaction::commit() {
    auto committed = database_->connection_.execute("COMMIT");
    if (committed) {
        database_ = nullptr;
    }
    return committed;
}

} // namespace kpb::db
