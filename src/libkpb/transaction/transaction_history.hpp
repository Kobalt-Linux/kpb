// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "core/expected.hpp"
#include "db/database.hpp"
#include "db/transaction_item.hpp"
#include "db/transaction_log.hpp"

namespace kpb::transaction {

/// What a running transaction writes to the history (docs/spec/banco-local.md).
class TransactionHistory {
public:
    /// The command line and the --break-deps flag, as recorded.
    struct Command {
        std::string_view text;
        bool break_deps = false;
    };

    /// Records the transaction as running, in its own commit (D46).
    [[nodiscard]] static core::Expected<TransactionHistory>
    begin(db::Database& database, const Command& command,
          std::span<const db::TransactionItem> items);

    /// Marks the transaction done and its PostTransaction hooks pending (D30).
    /// Does not commit: it belongs to the SQL transaction that updates the packages.
    [[nodiscard]] core::Expected<void> record_done(std::span<const std::string> hooks);

    /// Marks the transaction failed, in its own commit.
    [[nodiscard]] core::Expected<void> record_failed();

    [[nodiscard]] std::int64_t id() const noexcept;
    [[nodiscard]] db::TransactionLog& log() noexcept;

private:
    TransactionHistory(db::TransactionLog log, std::int64_t id) noexcept;

    db::TransactionLog log_;
    std::int64_t id_;
};

} // namespace kpb::transaction
