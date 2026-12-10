// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <sys/types.h>

#include "db/install_reason.hpp"
#include "transaction/transaction_events.hpp"

namespace kpb::transaction {

/// What `kpb install <file...>` asks for (docs/arquitetura.md, section 4).
struct InstallOptions {
    std::filesystem::path root = "/";
    std::vector<std::filesystem::path> files; ///< In command line order.
    /// --asdeps or --asexplicit. Without it, a new package is explicit and an
    /// installed one keeps its reason (D54).
    std::optional<db::InstallReason> reason;
    bool reinstall = false;  ///< --reinstall: the same version may be installed again.
    bool downgrade = false;  ///< --downgrade: an older version may replace a newer one.
    bool break_deps = false; ///< --break-deps (D38).
    std::string command;     ///< The command line, for the history.
    /// The architecture packages must have, besides "any" (D104). Empty means the
    /// machine's own.
    std::string machine;
    /// The owner hook files must have: root (D56). Tests pass their own UID.
    uid_t hook_owner = 0;
    TransactionEvents events;
};

} // namespace kpb::transaction
