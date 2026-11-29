// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "db/transaction_item.hpp"
#include "db/transaction_status.hpp"

namespace kpb::db {

/// A recorded transaction with its items, as shown by `kpb history`.
struct TransactionEntry {
    std::int64_t id = 0;
    std::int64_t started_at = 0; ///< Unix time.
    std::optional<std::int64_t> finished_at;
    std::string command;
    bool break_deps = false; ///< --break-deps was used (D38).
    TransactionStatus status = TransactionStatus::Running;
    std::vector<TransactionItem> items;
};

} // namespace kpb::db
