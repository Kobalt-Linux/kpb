// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string_view>

#include "db/file_type.hpp"
#include "db/hook_status.hpp"
#include "db/install_reason.hpp"
#include "db/relation_kind.hpp"
#include "db/transaction_action.hpp"
#include "db/transaction_status.hpp"

namespace kpb::db {

// The text stored for each enum value, exactly as the CHECK constraints of the
// schema allow (docs/spec/banco-local.md). Reading returns nothing for a value
// the schema does not allow.

[[nodiscard]] std::string_view to_column_text(InstallReason reason) noexcept;
[[nodiscard]] std::optional<InstallReason>
install_reason_from_column(std::string_view text) noexcept;

[[nodiscard]] std::string_view to_column_text(RelationKind kind) noexcept;
[[nodiscard]] std::optional<RelationKind> relation_kind_from_column(std::string_view text) noexcept;

[[nodiscard]] std::string_view to_column_text(FileType type) noexcept;
[[nodiscard]] std::optional<FileType> file_type_from_column(std::string_view text) noexcept;

[[nodiscard]] std::string_view to_column_text(TransactionStatus status) noexcept;
[[nodiscard]] std::optional<TransactionStatus>
transaction_status_from_column(std::string_view text) noexcept;

[[nodiscard]] std::string_view to_column_text(HookStatus status) noexcept;
[[nodiscard]] std::optional<HookStatus> hook_status_from_column(std::string_view text) noexcept;

[[nodiscard]] std::string_view to_column_text(TransactionAction action) noexcept;
[[nodiscard]] std::optional<TransactionAction>
transaction_action_from_column(std::string_view text) noexcept;

} // namespace kpb::db
