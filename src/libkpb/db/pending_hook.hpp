// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>

namespace kpb::db {

/// A PostTransaction hook recorded as pending and never finished (D30).
struct PendingHook {
    std::int64_t transaction_id = 0;
    std::string hook; ///< File name of the .hook.
};

} // namespace kpb::db
