// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>

#include "db/install_reason.hpp"
#include "db/transaction_action.hpp"

namespace kpb::db {

/// One package touched by a transaction (transaction_items).
struct TransactionItem {
    TransactionAction action = TransactionAction::Install;
    std::string name;
    std::optional<std::string> old_version; ///< "[epoch:]pkgver-pkgrel"
    std::optional<std::string> new_version;
    std::optional<InstallReason> old_reason; ///< Set when the reason changes.
    std::optional<InstallReason> new_reason;
};

} // namespace kpb::db
