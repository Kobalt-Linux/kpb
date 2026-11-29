// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"

namespace kpb::db {

/// Makes sure <root>/var/lib/kpb exists before the lock is taken (D78).
///
/// Every missing level (var, var/lib, var/lib/kpb) is created with mode 0755,
/// whatever the umask, so that a transaction can start on an empty root during
/// bootstrap. Existing directories are left as they are. The root itself must exist.
[[nodiscard]] core::Expected<void> prepare_database_directory(const std::filesystem::path& root);

} // namespace kpb::db
