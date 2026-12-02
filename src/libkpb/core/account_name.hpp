// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace kpb::core {

/// A user or group name, with the sysusers.d rule [a-z_][a-z0-9_-]* (D82). Shared
/// by every module that names accounts.
[[nodiscard]] bool is_valid_account_name(std::string_view name) noexcept;

} // namespace kpb::core
