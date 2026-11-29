// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace kpb::db {

/// The schema migrations, in order. Migration i (0-based) takes the database from
/// version i to version i + 1, so the newest version is the number of migrations.
[[nodiscard]] std::span<const std::string_view> schema_migrations() noexcept;

/// Version of the schema this build of KPB writes (docs/spec/banco-local.md).
[[nodiscard]] std::int64_t current_schema_version() noexcept;

} // namespace kpb::db
