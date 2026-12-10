// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <string_view>

namespace kpb::transaction {

/// What a transaction tells its frontend while it runs (D177). Only the
/// frontend talks to the terminal (docs/convencoes.md). The callback may be empty.
struct TransactionEvents {
    /// A hook is about to run: its file name and its Description, empty if it
    /// has none (docs/spec/hooks.md).
    std::function<void(std::string_view hook, std::string_view description)> hook_started;
};

} // namespace kpb::transaction
