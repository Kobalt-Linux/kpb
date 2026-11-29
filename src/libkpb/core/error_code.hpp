// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::core {

/// Identifies what went wrong. Codes carry no text: the frontend translates them
/// into a message for the user (D58, D59).
enum class ErrorCode : std::uint8_t {
    // version module
    InvalidEpoch,
    InvalidPkgver,
    InvalidPkgrel,
    MissingPkgrel,
    InvalidConstraint,
};

} // namespace kpb::core
