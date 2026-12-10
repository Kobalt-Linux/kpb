// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/sqlite_connection.hpp"

#include <cstring>
#include <mutex>
#include <utility>

#include <sqlite3.h>

#include "db/sqlite_statement.hpp"

namespace kpb::db {

namespace {

/// How long a connection waits for a lock held by another SQLite connection.
constexpr int busy_timeout_milliseconds = 5000;

std::unexpected<core::Error> query_failed(std::string message) {
    return std::unexpected(core::Error(core::ErrorCode::DatabaseQueryFailed, {std::move(message)}));
}

constexpr const char* vfs_name = "kpb";

/// The unix VFS resolves the symlinks of a database path from its text (SQLite
/// 3.39 and later). That would turn /proc/self/fd/<n> back into the path the
/// directory had, and undo the descriptor the KPB holds (D181). An absolute path
/// is therefore used as it is, and the kernel resolves it.
int full_pathname_as_given(sqlite3_vfs* vfs, const char* name, int size, char* output) {
    if (name[0] != '/') {
        // The system VFS, which our copy was made from, is still the default.
        return sqlite3_vfs_find(nullptr)->xFullPathname(vfs, name, size, output);
    }
    const std::size_t length = std::strlen(name);
    if (std::cmp_greater_equal(length, size)) {
        return SQLITE_CANTOPEN;
    }
    std::memcpy(output, name, length + 1);
    return SQLITE_OK;
}

/// Registers, once, the system VFS with full_pathname_as_given.
void register_vfs() {
    static std::once_flag registered;
    static sqlite3_vfs vfs{};
    std::call_once(registered, [] {
        vfs = *sqlite3_vfs_find(nullptr);
        vfs.zName = vfs_name;
        vfs.pNext = nullptr;
        vfs.xFullPathname = full_pathname_as_given;
        sqlite3_vfs_register(&vfs, 0);
    });
}

int open_flags(OpenMode mode) noexcept {
    return mode == OpenMode::ReadOnly ? SQLITE_OPEN_READONLY
                                      : SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE;
}

} // namespace

void SqliteConnection::Closer::operator()(sqlite3* handle) const noexcept {
    sqlite3_close_v2(handle);
}

SqliteConnection::SqliteConnection(std::unique_ptr<sqlite3, Closer> handle) noexcept
    : handle_(std::move(handle)) {}

core::Expected<SqliteConnection> SqliteConnection::open(const std::filesystem::path& file,
                                                        OpenMode mode) {
    return open(DatabaseFile{.access = file, .shown = file}, mode);
}

core::Expected<SqliteConnection> SqliteConnection::open(const DatabaseFile& file, OpenMode mode) {
    register_vfs();
    sqlite3* raw_handle = nullptr;
    const int result =
        sqlite3_open_v2(file.access.c_str(), &raw_handle, open_flags(mode), vfs_name);
    // SQLite may return a handle even on failure; it must be closed either way.
    std::unique_ptr<sqlite3, Closer> handle(raw_handle);

    if (result != SQLITE_OK) {
        std::string message = handle ? sqlite3_errmsg(handle.get()) : sqlite3_errstr(result);
        return std::unexpected(core::Error(core::ErrorCode::DatabaseOpenFailed,
                                           {file.shown.string(), std::move(message)}));
    }

    sqlite3_extended_result_codes(handle.get(), 1);
    sqlite3_busy_timeout(handle.get(), busy_timeout_milliseconds);
    return SqliteConnection(std::move(handle));
}

core::Expected<void> SqliteConnection::execute(std::string_view sql) {
    const std::string statements(sql);
    char* raw_message = nullptr;
    const int result =
        sqlite3_exec(handle_.get(), statements.c_str(), nullptr, nullptr, &raw_message);
    const std::unique_ptr<char, decltype(&sqlite3_free)> message(raw_message, &sqlite3_free);

    if (result != SQLITE_OK) {
        return query_failed(message ? message.get() : sqlite3_errstr(result));
    }
    return {};
}

core::Expected<std::int64_t> SqliteConnection::query_integer(std::string_view sql) {
    auto statement = SqliteStatement::prepare(*this, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    const auto has_row = statement->step();
    if (!has_row) {
        return std::unexpected(has_row.error());
    }
    if (!*has_row) {
        return query_failed(std::string(sql)); // the statement returned no row
    }
    return statement->column_integer(0);
}

core::Expected<std::string> SqliteConnection::query_text(std::string_view sql) {
    auto statement = SqliteStatement::prepare(*this, sql);
    if (!statement) {
        return std::unexpected(statement.error());
    }
    const auto has_row = statement->step();
    if (!has_row) {
        return std::unexpected(has_row.error());
    }
    if (!*has_row) {
        return query_failed(std::string(sql)); // the statement returned no row
    }
    return statement->column_text(0);
}

core::Expected<void> SqliteConnection::keep_wal_file() {
    int persist = 1;
    const int result =
        sqlite3_file_control(handle_.get(), "main", SQLITE_FCNTL_PERSIST_WAL, &persist);
    if (result != SQLITE_OK) {
        return query_failed(sqlite3_errstr(result));
    }
    return {};
}

core::Expected<void> SqliteConnection::copy_to(const std::filesystem::path& destination) {
    auto statement = SqliteStatement::prepare(*this, "VACUUM INTO ?1");
    if (!statement) {
        return std::unexpected(statement.error());
    }
    statement->bind_text(1, destination.string());
    return statement->run();
}

std::int64_t SqliteConnection::last_insert_id() const noexcept {
    return sqlite3_last_insert_rowid(handle_.get());
}

std::int64_t SqliteConnection::changed_rows() const noexcept {
    return sqlite3_changes64(handle_.get());
}

std::string SqliteConnection::last_error_message() const {
    return sqlite3_errmsg(handle_.get());
}

} // namespace kpb::db
