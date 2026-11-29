// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

namespace kpb::db {

// Locations from docs/spec/banco-local.md, relative to the root given by --root.

/// <root>/var/lib/kpb
[[nodiscard]] std::filesystem::path database_directory(const std::filesystem::path& root);

/// <root>/var/lib/kpb/kpb.db
[[nodiscard]] std::filesystem::path database_file(const std::filesystem::path& root);

/// <root>/var/lib/kpb/db.lck
[[nodiscard]] std::filesystem::path lock_file(const std::filesystem::path& root);

} // namespace kpb::db
