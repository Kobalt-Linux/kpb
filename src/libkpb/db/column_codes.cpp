// SPDX-License-Identifier: GPL-3.0-or-later
#include "db/column_codes.hpp"

#include <array>
#include <utility>

namespace kpb::db {

namespace {

/// Looks a text up in a table of (value, text) pairs.
template <typename Enum, std::size_t Size>
std::optional<Enum> lookup(const std::array<std::pair<Enum, std::string_view>, Size>& table,
                           std::string_view text) noexcept {
    for (const auto& [value, value_text] : table) {
        if (value_text == text) {
            return value;
        }
    }
    return std::nullopt;
}

/// Finds the text of a value in a table of (value, text) pairs.
template <typename Enum, std::size_t Size>
std::string_view text_of(const std::array<std::pair<Enum, std::string_view>, Size>& table,
                         Enum value) noexcept {
    for (const auto& [table_value, text] : table) {
        if (table_value == value) {
            return text;
        }
    }
    return {};
}

constexpr std::array<std::pair<InstallReason, std::string_view>, 2> install_reasons = {{
    {InstallReason::Explicit, "explicit"},
    {InstallReason::Dependency, "dependency"},
}};

constexpr std::array<std::pair<RelationKind, std::string_view>, 5> relation_kinds = {{
    {RelationKind::Depends, "depends"},
    {RelationKind::Optdepends, "optdepends"},
    {RelationKind::Provides, "provides"},
    {RelationKind::Conflicts, "conflicts"},
    {RelationKind::Replaces, "replaces"},
}};

constexpr std::array<std::pair<FileType, std::string_view>, 2> file_types = {{
    {FileType::File, "f"},
    {FileType::Symlink, "l"},
}};

constexpr std::array<std::pair<TransactionStatus, std::string_view>, 3> transaction_statuses = {{
    {TransactionStatus::Running, "running"},
    {TransactionStatus::Done, "done"},
    {TransactionStatus::Failed, "failed"},
}};

constexpr std::array<std::pair<HookStatus, std::string_view>, 3> hook_statuses = {{
    {HookStatus::Pending, "pending"},
    {HookStatus::Done, "done"},
    {HookStatus::Failed, "failed"},
}};

constexpr std::array<std::pair<TransactionAction, std::string_view>, 6> transaction_actions = {{
    {TransactionAction::Install, "install"},
    {TransactionAction::Upgrade, "upgrade"},
    {TransactionAction::Reinstall, "reinstall"},
    {TransactionAction::Downgrade, "downgrade"},
    {TransactionAction::Remove, "remove"},
    {TransactionAction::Mark, "mark"},
}};

} // namespace

std::string_view to_column_text(InstallReason reason) noexcept {
    return text_of(install_reasons, reason);
}

std::optional<InstallReason> install_reason_from_column(std::string_view text) noexcept {
    return lookup(install_reasons, text);
}

std::string_view to_column_text(RelationKind kind) noexcept {
    return text_of(relation_kinds, kind);
}

std::optional<RelationKind> relation_kind_from_column(std::string_view text) noexcept {
    return lookup(relation_kinds, text);
}

std::string_view to_column_text(FileType type) noexcept {
    return text_of(file_types, type);
}

std::optional<FileType> file_type_from_column(std::string_view text) noexcept {
    return lookup(file_types, text);
}

std::string_view to_column_text(TransactionStatus status) noexcept {
    return text_of(transaction_statuses, status);
}

std::optional<TransactionStatus> transaction_status_from_column(std::string_view text) noexcept {
    return lookup(transaction_statuses, text);
}

std::string_view to_column_text(HookStatus status) noexcept {
    return text_of(hook_statuses, status);
}

std::optional<HookStatus> hook_status_from_column(std::string_view text) noexcept {
    return lookup(hook_statuses, text);
}

std::string_view to_column_text(TransactionAction action) noexcept {
    return text_of(transaction_actions, action);
}

std::optional<TransactionAction> transaction_action_from_column(std::string_view text) noexcept {
    return lookup(transaction_actions, text);
}

} // namespace kpb::db
