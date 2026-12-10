// SPDX-License-Identifier: GPL-3.0-or-later
#include "installed_database.hpp"

#include "db/database_paths.hpp"

namespace kpb::cli {

core::Expected<std::optional<db::Database>>
open_installed_database(const std::filesystem::path& root) {
    auto database = db::Database::open_read_only_in(root);
    if (!database) {
        if (database.error().code() == core::ErrorCode::DatabaseNotFound) {
            return std::nullopt;
        }
        return std::unexpected(database.error());
    }
    return std::optional<db::Database>(std::move(*database));
}

} // namespace kpb::cli
