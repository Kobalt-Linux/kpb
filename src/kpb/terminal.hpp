// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "core/error.hpp"
#include "core/warning.hpp"

namespace kpb::cli {

// Only the CLI talks to the terminal (docs/convencoes.md). What a command
// produces goes to standard output; messages, warnings and errors go to
// standard error (D153).

/// "error: <text>" on standard error.
void print_error(std::string_view text);
void print_error(const core::Error& error);

/// "warning: <text>" on standard error, one line each.
void print_warnings(std::span<const core::Warning> warnings);

/// A message without prefix on standard error.
void print_message(std::string_view text);

/// One line of the command's result on standard output.
void print_result(std::string_view text);

/// How a confirmation ended (D152).
enum class Confirmation : std::uint8_t {
    Accepted,
    Declined,
    NeedsYes, ///< No terminal to ask on, and --yes was not given.
};

/// What a confirmation depends on.
struct ConfirmationRequest {
    bool assume_yes = false; ///< --yes
    bool break_deps = false; ///< --break-deps asks even with --yes (D38).
};

/// Asks "Continue? [Y/n]" on the terminal, where an empty answer is yes.
[[nodiscard]] Confirmation confirm(const ConfirmationRequest& request);

} // namespace kpb::cli
