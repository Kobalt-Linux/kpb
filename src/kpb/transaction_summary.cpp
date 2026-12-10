// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction_summary.hpp"

#include <algorithm>
#include <cwchar>
#include <format>

#include "i18n/translation.hpp"

namespace kpb::cli {

namespace {

std::string versions(const db::TransactionItem& item) {
    if (item.old_version && item.new_version && *item.old_version != *item.new_version) {
        return std::format("{} -> {}", *item.old_version, *item.new_version);
    }
    return item.new_version.value_or(item.old_version.value_or(""));
}

} // namespace

std::string action_name(db::TransactionAction action) {
    using enum db::TransactionAction;
    switch (action) {
    case Install:
        return i18n::tr("install");
    case Upgrade:
        return i18n::tr("upgrade");
    case Reinstall:
        return i18n::tr("reinstall");
    case Downgrade:
        return i18n::tr("downgrade");
    case Remove:
        return i18n::tr("remove");
    case Mark:
        return i18n::tr("mark");
    }
    return {};
}

std::vector<std::string> summary_lines(std::span<const db::TransactionItem> items) {
    std::size_t action_width = 0;
    std::size_t name_width = 0;
    for (const db::TransactionItem& item : items) {
        action_width = std::max(action_width, action_name(item.action).size());
        name_width = std::max(name_width, item.name.size());
    }
    std::vector<std::string> lines;
    lines.reserve(items.size());
    for (const db::TransactionItem& item : items) {
        lines.push_back(std::format("  {:<{}}  {:<{}}  {}", action_name(item.action), action_width,
                                    item.name, name_width, versions(item)));
    }
    return lines;
}

} // namespace kpb::cli
