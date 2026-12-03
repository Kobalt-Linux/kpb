// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::hooks {

/// What a [Trigger] compares its targets with (docs/spec/hooks.md).
enum class HookTriggerType : std::uint8_t {
    Path,    ///< The files and symlinks the transaction touches (D56).
    Package, ///< The names of the packages it touches.
};

} // namespace kpb::hooks
