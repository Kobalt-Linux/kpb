// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "process/output_copy.hpp"

namespace kpb::process {

/// How run_process() starts a program.
struct ProcessOptions {
    /// arguments[0] is the program, by absolute path: PATH is not searched.
    std::span<const std::string> arguments;
    /// If set, the program runs in a chroot of this directory (needs privileges).
    std::optional<std::filesystem::path> root;
    /// Working directory, inside the root when there is one.
    std::filesystem::path working_directory = "/";
    /// The whole environment, as "NAME=value" entries. Nothing is inherited.
    std::span<const std::string> environment;
    /// Written to the program's standard input, which is then closed. Without
    /// it, standard input is inherited.
    std::optional<std::string_view> standard_input;
    /// If set, the program's standard output and error are copied, as they
    /// arrive, to the log and the listener (D132); with run_process_for_output(),
    /// only standard error is. It cannot be combined with `standard_input`.
    std::optional<OutputCopy> output_copy;
};

} // namespace kpb::process
