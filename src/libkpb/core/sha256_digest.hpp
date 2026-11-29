// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <cstdint>

namespace kpb::core {

/// A SHA-256 hash (D21): 32 raw bytes. Shared by every module that stores or
/// compares hashes, so that none of them depends on another just for the type.
using Sha256Digest = std::array<std::uint8_t, 32>;

} // namespace kpb::core
