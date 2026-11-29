// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::db {

/// transactions.status. A transaction found as Running without the lock held
/// was interrupted (D18).
enum class TransactionStatus : std::uint8_t {
    Running,
    Done,
    Failed,
};

} // namespace kpb::db
