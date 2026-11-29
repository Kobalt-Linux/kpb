// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "core/sha256_digest.hpp"

namespace kpb::core {

/// Lowercase hexadecimal, two digits per byte.
[[nodiscard]] std::string to_lowercase_hex(std::span<const std::uint8_t> bytes);

/// Reads a SHA-256 hash written as exactly 64 lowercase hexadecimal digits (D82).
[[nodiscard]] std::optional<Sha256Digest> sha256_from_hex(std::string_view text) noexcept;

} // namespace kpb::core
