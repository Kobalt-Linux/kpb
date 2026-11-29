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

void SqliteStatement::bind_text(int index, std::string_view value) {
    remember_binding_result(sqlite3_bind_text(statement_.get(), index, value.data(),
                                              static_cast<int>(value.size()), SQLITE_TRANSIENT));
}

void SqliteStatement::bind_integer(int index, std::int64_t value) {
    remember_binding_result(sqlite3_bind_int64(statement_.get(), index, value));
}

void SqliteStatement::bind_blob(int index, std::span<const std::uint8_t> value) {
    remember_binding_result(sqlite3_bind_blob(statement_.get(), index, value.data(),
                                              static_cast<int>(value.size()), SQLITE_TRANSIENT));
}

void SqliteStatement::bind_null(int index) {
    remember_binding_result(sqlite3_bind_null(statement_.get(), index));
}

void SqliteStatement::bind_optional_text(int index, const std::optional<std::string>& value) {
    if (value) {
        bind_text(index, *value);
    } else {
        bind_null(index);
    }
}

core::Expected<bool> SqliteStatement::step() {
    if (binding_error_) {
        return std::unexpected(*binding_error_);
    }
    const int result = sqlite3_step(statement_.get());
    if (result == SQLITE_ROW) {
        return true;
    }
    if (result == SQLITE_DONE) {
        return false;
    }
    return std::unexpected(query_error());
}

core::Expected<void> SqliteStatement::run() {
    const auto stepped = step();
    if (!stepped) {
        return std::unexpected(stepped.error());
    }
    return {};
}

void SqliteStatement::reset() {
    sqlite3_reset(statement_.get());
    sqlite3_clear_bindings(statement_.get());
    binding_error_.reset();
}

bool SqliteStatement::column_is_null(int index) const {
    return sqlite3_column_type(statement_.get(), index) == SQLITE_NULL;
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

std::optional<std::string> SqliteStatement::column_optional_text(int index) const {
    if (column_is_null(index)) {
        return std::nullopt;
    }
    return column_text(index);
}

std::vector<std::uint8_t> SqliteStatement::column_blob(int index) const {
    const auto* data =
        static_cast<const std::uint8_t*>(sqlite3_column_blob(statement_.get(), index));
    const int size = sqlite3_column_bytes(statement_.get(), index);
    if (data == nullptr) {
        return {};
    }
    return {data, data + size};
}

void SqliteStatement::remember_binding_result(int result) {
    if (result != SQLITE_OK && !binding_error_) {
        binding_error_ = query_error();
    }
}

core::Error SqliteStatement::query_error() const {
    return core::Error(core::ErrorCode::DatabaseQueryFailed, {sqlite3_errmsg(connection_)});
}

} // namespace kpb::db
