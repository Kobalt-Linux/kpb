// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>

#include "core/expected.hpp"
#include "db/database.hpp"

namespace kpb::cli {

/// Opens the database of `root` for reading. A root without a database has
/// nothing installed: that is nothing, not an error.
[[nodiscard]] core::Expected<std::optional<db::Database>>
open_installed_database(const std::filesystem::path& root);

} // namespace kpb::cli
