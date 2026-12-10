// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>

#include "core/warning.hpp"
#include "db/database.hpp"

namespace kpb::transaction {

/// Empties the -wal file after a transaction was committed (D54). The
/// transaction is done by then, so nothing here can fail it: a reader that kept
/// the journal, or a failed checkpoint, is only a warning (D190).
[[nodiscard]] std::optional<core::Warning> checkpoint_after_commit(db::Database& database);

} // namespace kpb::transaction
