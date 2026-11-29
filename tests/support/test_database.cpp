// SPDX-License-Identifier: GPL-3.0-or-later
#include "test_database.hpp"

#include <filesystem>
#include <stdexcept>

#include "db/database_directory.hpp"
#include "db/database_paths.hpp"
#include "db/sqlite_connection.hpp"

namespace kpb::tests {

namespace {

db::TransactionLock acquire_lock(const std::filesystem::path& root) {
    if (!db::prepare_database_directory(root)) {
        throw std::runtime_error("cannot prepare the database directory");
    }
    return db::TransactionLock::acquire(db::lock_file(root)).value();
}

} // namespace

TestDatabase::TestDatabase()
    : lock_(acquire_lock(root_.path())),
      database_(db::Database::open_for_writing(db::database_file(root_.path()), lock_).value()) {}

db::Database& TestDatabase::database() noexcept {
    return database_;
}

std::int64_t TestDatabase::query(const std::string& sql) const {
    auto connection =
        db::SqliteConnection::open(db::database_file(root_.path()), db::OpenMode::ReadOnly).value();
    return connection.query_integer(sql).value();
}

} // namespace kpb::tests
