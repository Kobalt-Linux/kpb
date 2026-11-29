// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/sqlite_statement.hpp"

#include <utility>

#include <sqlite3.h>

#include "db/sqlite_connection.hpp"

namespace kpb::db {

void SqliteStatement::Finalizer::operator()(sqlite3_stmt* statement) const noexcept {
    sqlite3_finalize(statement);
}

SqliteStatement::SqliteStatement(sqlite3* connection,
                                 std::unique_ptr<sqlite3_stmt, Finalizer> statement) noexcept
    : connection_(connection), statement_(std::move(statement)) {}

core::Expected<SqliteStatement> SqliteStatement::prepare(SqliteConnection& connection,
                                                         std::string_view sql) {
    sqlite3* handle = connection.handle_.get();
    sqlite3_stmt* raw_statement = nullptr;
    const int result = sqlite3_prepare_v3(handle, sql.data(), static_cast<int>(sql.size()), 0,
                                          &raw_statement, nullptr);
    std::unique_ptr<sqlite3_stmt, Finalizer> statement(raw_statement);

    if (result != SQLITE_OK) {
        return std::unexpected(
            core::Error(core::ErrorCode::DatabaseQueryFailed, {connection.last_error_message()}));
    }
    return SqliteStatement(handle, std::move(statement));
}

core::Expected<void> SqliteStatement::bind_text(int index, std::string_view value) {
    const int result = sqlite3_bind_text(statement_.get(), index, value.data(),
                                         static_cast<int>(value.size()), SQLITE_TRANSIENT);
    if (result != SQLITE_OK) {
        return std::unexpected(query_error());
    }
    return {};
}

core::Expected<void> SqliteStatement::bind_integer(int index, std::int64_t value) {
    if (sqlite3_bind_int64(statement_.get(), index, value) != SQLITE_OK) {
        return std::unexpected(query_error());
    }
    return {};
}

core::Expected<bool> SqliteStatement::step() {
    const int result = sqlite3_step(statement_.get());
    if (result == SQLITE_ROW) {
        return true;
    }
    if (result == SQLITE_DONE) {
        return false;
    }
    return std::unexpected(query_error());
}

std::int64_t SqliteStatement::column_integer(int index) const {
    return sqlite3_column_int64(statement_.get(), index);
}

std::string SqliteStatement::column_text(int index) const {
    const auto* text = sqlite3_column_text(statement_.get(), index);
    const int size = sqlite3_column_bytes(statement_.get(), index);
    if (text == nullptr) {
        return {};
    }
    return {reinterpret_cast<const char*>(text), static_cast<std::size_t>(size)};
}

core::Error SqliteStatement::query_error() const {
    return core::Error(core::ErrorCode::DatabaseQueryFailed, {sqlite3_errmsg(connection_)});
}

} // namespace kpb::db
