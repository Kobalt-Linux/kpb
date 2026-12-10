// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <sys/types.h>

#include "transaction/transaction_events.hpp"

namespace kpb::transaction {

/// What `kpb remove <name...>` asks for (docs/arquitetura.md, section 4).
struct RemoveOptions {
    std::filesystem::path root = "/";
    std::vector<std::string> names; ///< In command line order.
    bool break_deps = false;        ///< --break-deps (D38).
    std::string command;            ///< The command line, for the history.
    /// The owner hook files must have: root (D56). Tests pass their own UID.
    uid_t hook_owner = 0;
    TransactionEvents events;
};

} // namespace kpb::transaction
