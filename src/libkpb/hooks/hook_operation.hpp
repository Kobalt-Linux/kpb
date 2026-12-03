// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::hooks {

/// What a transaction does to a package, as hooks see it.
enum class HookOperation : std::uint8_t {
    Install,
    Upgrade,
    Remove,
};

} // namespace kpb::hooks
