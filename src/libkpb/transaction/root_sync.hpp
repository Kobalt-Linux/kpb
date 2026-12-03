// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"

namespace kpb::transaction {

/// Flushes the file system that holds `root` to disk (syncfs(2)), so that the
/// database never records files that are not there yet (D112).
[[nodiscard]] core::Expected<void> sync_root(const std::filesystem::path& root);

} // namespace kpb::transaction
