// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>

#include "process/output_copy.hpp"

namespace kpb::process {

/// The read ends a parent drains while its child runs. -1 means "not used".
struct OutputStreams {
    /// Collected into the returned text (run_process_for_output()).
    int collected = -1;
    /// Copied, as it arrives, to `copy`.
    int logged = -1;
    const OutputCopy* copy = nullptr;
};

/// Reads both streams until each reaches end-of-file, so that neither can fill
/// up and block the child while the other is being read. Returns the collected
/// text, or nothing (with errno set) if reading fails. A failed write to the
/// log does not stop the program; the log simply misses it.
[[nodiscard]] std::optional<std::string> pump_output(const OutputStreams& streams);

} // namespace kpb::process
