// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/database_paths.hpp"

namespace kpb::db {

std::filesystem::path database_directory(const std::filesystem::path& root) {
    return root / "var" / "lib" / "kpb";
}

std::filesystem::path database_file(const std::filesystem::path& root) {
    return database_directory(root) / "kpb.db";
}

std::filesystem::path lock_file(const std::filesystem::path& root) {
    return database_directory(root) / "db.lck";
}

} // namespace kpb::db
