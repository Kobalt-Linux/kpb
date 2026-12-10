// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <string_view>

namespace kpb::process {

/// Receives the output of a program as it arrives. The library never writes to
/// the terminal itself: a frontend decides what to show (docs/convencoes.md).
using OutputListener = std::function<void(std::string_view)>;

/// Where the output of a logged program goes (D132).
struct OutputCopy {
    int log_file = -1;       ///< Always written, e.g. build.log.
    OutputListener listener; ///< Also called with each piece, if set.
};

} // namespace kpb::process
