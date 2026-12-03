// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>

#include "core/expected.hpp"
#include "core/sha256_digest.hpp"

namespace kpb::transaction {

/// The SHA-256 of a regular file on disk, or nothing if there is no regular
/// file at `path` (missing, or something else, never followed if a symlink).
[[nodiscard]] core::Expected<std::optional<core::Sha256Digest>>
hash_of_regular_file(const std::filesystem::path& path);

} // namespace kpb::transaction
