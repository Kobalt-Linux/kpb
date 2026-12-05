// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"
#include "core/sha256_digest.hpp"

namespace kpb::fetch {

/// The SHA-256 of a regular file. The path itself is never followed if it is a
/// symlink, so the file read is the one the caller named.
[[nodiscard]] core::Expected<core::Sha256Digest> sha256_of_file(const std::filesystem::path& file);

} // namespace kpb::fetch
