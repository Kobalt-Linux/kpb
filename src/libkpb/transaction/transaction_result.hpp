// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <vector>

#include "core/warning.hpp"

namespace kpb::transaction {

/// How an executed transaction ended.
struct TransactionResult {
    std::int64_t transaction_id = 0;
    std::vector<core::Warning> warnings;
};

} // namespace kpb::transaction
