// SPDX-License-Identifier: GPL-3.0-or-later
#include "test_database.hpp"

#include <filesystem>
#include <stdexcept>
#include <utility>

#include "db/database_directory.hpp"
#include "db/database_paths.hpp"
#include "db/sqlite_connection.hpp"

namespace kpb::tests {

db::DatabaseDirectory prepared_database_directory(const std::filesystem::path& root) {
    auto opened = fs::RootDirectory::open(root);
    auto directory =
        opened ? db::DatabaseDirectory::prepare(*opened) : std::unexpected(opened.error());
    if (!directory) {
        throw std::runtime_error("cannot prepare the database directory");
    }
    return std::move(*directory);
}

TestDatabase::TestDatabase()
    : lock_(db::TransactionLock::acquire(prepared_database_directory(root_.path())).value()),
      database_(db::Database::open_for_writing(prepared_database_directory(root_.path()), lock_)
                    .value()) {}

db::Database& TestDatabase::database() noexcept {
    return database_;
}

std::int64_t TestDatabase::query(const std::string& sql) const {
    auto connection =
        db::SqliteConnection::open(db::database_file(root_.path()), db::OpenMode::ReadOnly).value();
    return connection.query_integer(sql).value();
}

} // namespace kpb::tests
