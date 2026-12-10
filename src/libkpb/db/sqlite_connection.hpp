// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include "core/expected.hpp"
#include "db/database_directory.hpp"
#include "db/open_mode.hpp"

struct sqlite3;

namespace kpb::db {

class SqliteStatement;

/// Owns one SQLite connection. Together with SqliteStatement, this is the only
/// code that touches the SQLite C API (D61).
class SqliteConnection {
public:
    /// Opens `file.access` as given: its symlinks are resolved by the kernel,
    /// never by SQLite from the text, so a path through /proc/self/fd keeps
    /// pointing at the directory held open (D181). Messages show `file.shown`.
    [[nodiscard]] static core::Expected<SqliteConnection> open(const DatabaseFile& file,
                                                               OpenMode mode);
    /// The same, for a path shown as it is.
    [[nodiscard]] static core::Expected<SqliteConnection> open(const std::filesystem::path& file,
                                                               OpenMode mode);

    /// Runs one or more statements that return no rows.
    [[nodiscard]] core::Expected<void> execute(std::string_view sql);

    /// Runs a statement that returns a single integer, such as "PRAGMA user_version".
    [[nodiscard]] core::Expected<std::int64_t> query_integer(std::string_view sql);

    /// Runs a statement that returns a single text value, such as "PRAGMA journal_mode".
    [[nodiscard]] core::Expected<std::string> query_text(std::string_view sql);

    /// Keeps the -wal file after the last connection closes (SQLITE_FCNTL_PERSIST_WAL).
    [[nodiscard]] core::Expected<void> keep_wal_file();

    /// Writes a consistent copy of the database to `destination`, which must not exist.
    [[nodiscard]] core::Expected<void> copy_to(const std::filesystem::path& destination);

    /// Row id of the last row inserted through this connection.
    [[nodiscard]] std::int64_t last_insert_id() const noexcept;

    /// Rows changed by the last INSERT, UPDATE or DELETE.
    [[nodiscard]] std::int64_t changed_rows() const noexcept;

private:
    friend class SqliteStatement;

    struct Closer {
        void operator()(sqlite3* handle) const noexcept;
    };

    explicit SqliteConnection(std::unique_ptr<sqlite3, Closer> handle) noexcept;

    [[nodiscard]] std::string last_error_message() const;

    std::unique_ptr<sqlite3, Closer> handle_;
};

} // namespace kpb::db
