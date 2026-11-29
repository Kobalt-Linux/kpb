// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::db {

/// transaction_items.action (D39, D54).
enum class TransactionAction : std::uint8_t {
    Install,
    Upgrade,
    Reinstall,
    Downgrade,
    Remove,
    Mark,
};

} // namespace kpb::db
