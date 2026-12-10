// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <string_view>

#include "process/output_copy.hpp"

namespace kpb::build {

/// What a build tells its frontend while it runs (docs/convencoes.md: only the
/// frontend talks to the terminal). Either callback may be empty.
///
/// As root, the build steps run in a child process (D48), and so do these
/// callbacks: they may write to the terminal, but changes they make to memory
/// are not seen by the caller.
struct BuildEvents {
    /// A phase function is about to run: "prepare", "build", "check" or "package".
    std::function<void(std::string_view phase)> phase_started;
    /// Output of bash, from kpbuild-dump and the phases, as it arrives (D132).
    process::OutputListener output;
};

} // namespace kpb::build
