// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <span>
#include <string>

#include "core/expected.hpp"

namespace kpb::process {

/// Runs a program and waits for it. `arguments[0]` is the program, looked up in
/// PATH; the rest are passed as they are, without a shell. Standard input,
/// output and error are inherited.
///
/// Fails with ProcessStartFailed if the program cannot be started and with
/// ProcessFailed if it does not exit with status 0.
[[nodiscard]] core::Expected<void> run_command(std::span<const std::string> arguments);

} // namespace kpb::process
