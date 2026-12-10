// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>
#include <vector>

#include "db/transaction_item.hpp"

namespace kpb::cli {

/// The lines of the summary shown before a transaction (D152): each package
/// with what happens to it and its versions, e.g. "upgrade  zlib  1.3-1 -> 1.3.1-1".
[[nodiscard]] std::vector<std::string> summary_lines(std::span<const db::TransactionItem> items);

/// The translated name of an action ("install", "remove"...).
[[nodiscard]] std::string action_name(db::TransactionAction action);

} // namespace kpb::cli
