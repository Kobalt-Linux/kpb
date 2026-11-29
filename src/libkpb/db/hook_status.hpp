// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::db {

/// transaction_hooks.status (D30).
enum class HookStatus : std::uint8_t {
    Pending,
    Done,
    Failed,
};

} // namespace kpb::db
