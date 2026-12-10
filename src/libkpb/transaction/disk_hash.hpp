// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string_view>

#include "core/expected.hpp"
#include "core/sha256_digest.hpp"
#include "fs/root_directory.hpp"

namespace kpb::transaction {

/// The SHA-256 of the regular file at `relative` below the root, or nothing if
/// there is none: missing, something else, or reached only through a symlink,
/// which is never followed (D110, D181).
[[nodiscard]] core::Expected<std::optional<core::Sha256Digest>>
hash_of_regular_file(const fs::RootDirectory& root, std::string_view relative);

} // namespace kpb::transaction
