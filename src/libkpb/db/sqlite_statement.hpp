// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/expected.hpp"

struct sqlite3;
struct sqlite3_stmt;

namespace kpb::db {

class SqliteConnection;

/// A prepared SQLite statement. Parameters and columns are numbered as in
/// SQLite: parameters from 1, columns from 0.
///
/// Binding never fails on the spot: the first binding error is kept and
/// returned by the next step(), so a statement can be filled without checking
/// every call.
class SqliteStatement {
public:
    [[nodiscard]] static core::Expected<SqliteStatement> prepare(SqliteConnection& connection,
                                                                 std::string_view sql);

    void bind_text(int index, std::string_view value);
    void bind_integer(int index, std::int64_t value);
    void bind_blob(int index, std::span<const std::uint8_t> value);
    void bind_null(int index);
    void bind_optional_text(int index, const std::optional<std::string>& value);

    /// Advances to the next row. Returns true while a row is available and false
    /// once the statement has finished.
    [[nodiscard]] core::Expected<bool> step();

    /// Runs a statement that returns no rows.
    [[nodiscard]] core::Expected<void> run();

    /// Makes the statement ready to run again, clearing every binding.
    void reset();

    [[nodiscard]] bool column_is_null(int index) const;
    [[nodiscard]] std::int64_t column_integer(int index) const;
    [[nodiscard]] std::string column_text(int index) const;
    [[nodiscard]] std::optional<std::string> column_optional_text(int index) const;
    [[nodiscard]] std::vector<std::uint8_t> column_blob(int index) const;

private:
    struct Finalizer {
        void operator()(sqlite3_stmt* statement) const noexcept;
    };

    SqliteStatement(sqlite3* connection,
                    std::unique_ptr<sqlite3_stmt, Finalizer> statement) noexcept;

    void remember_binding_result(int result);
    [[nodiscard]] core::Error query_error() const;

    sqlite3* connection_; // not owned
    std::unique_ptr<sqlite3_stmt, Finalizer> statement_;
    std::optional<core::Error> binding_error_;
};

} // namespace kpb::db
