// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "core/expected.hpp"

struct sqlite3;
struct sqlite3_stmt;

namespace kpb::db {

class SqliteConnection;

/// A prepared SQLite statement. Parameters and columns are numbered as in
/// SQLite: parameters from 1, columns from 0.
class SqliteStatement {
public:
    [[nodiscard]] static core::Expected<SqliteStatement> prepare(SqliteConnection& connection,
                                                                 std::string_view sql);

    [[nodiscard]] core::Expected<void> bind_text(int index, std::string_view value);
    [[nodiscard]] core::Expected<void> bind_integer(int index, std::int64_t value);

    /// Advances to the next row. Returns true while a row is available and false
    /// once the statement has finished.
    [[nodiscard]] core::Expected<bool> step();

    [[nodiscard]] std::int64_t column_integer(int index) const;
    [[nodiscard]] std::string column_text(int index) const;

private:
    struct Finalizer {
        void operator()(sqlite3_stmt* statement) const noexcept;
    };

    SqliteStatement(sqlite3* connection,
                    std::unique_ptr<sqlite3_stmt, Finalizer> statement) noexcept;

    [[nodiscard]] core::Error query_error() const;

    sqlite3* connection_; // not owned
    std::unique_ptr<sqlite3_stmt, Finalizer> statement_;
};

} // namespace kpb::db
