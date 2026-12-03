// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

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

} // namespace kpb::process
