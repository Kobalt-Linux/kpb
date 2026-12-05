// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

#include "core/expected.hpp"
#include "process/process_options.hpp"

namespace kpb::process {

/// Runs a program as described by `options` and waits for it, without a shell.
/// Unlike run_command(), it can enter a chroot, sets the whole environment and
/// can feed standard input: what hooks need (D56).
///
/// Fails with ProcessStartFailed if the program cannot be started (including a
/// failed chroot or chdir), ProcessFailed on a non-zero exit status and
/// ProcessKilled if a signal ends it.
[[nodiscard]] core::Expected<void> run_process(const ProcessOptions& options);

/// Like run_process(), but returns what the program writes to standard output.
/// Standard error is still inherited. `standard_input` must not be set, which
/// keeps the two pipes from blocking each other.
[[nodiscard]] core::Expected<std::string> run_process_for_output(const ProcessOptions& options);

} // namespace kpb::process
