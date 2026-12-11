// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "core/error.hpp"
#include "core/warning.hpp"

namespace kpb::cli {

/// Which layout characters may stay as they are.
enum class LineBreaks : std::uint8_t {
    Escaped,        ///< None: parameters of errors and warnings.
    Kept,           ///< Line breaks and tabs: messages and results.
    KeptWithReturns ///< Also carriage returns, for the progress lines of a build.
};

/// Text that may come from a package, a recipe or the disk, made safe for a
/// terminal (D187, D202): C0 controls, DEL, the C1 controls (U+0080 to U+009F)
/// and every byte that is not well-formed UTF-8 are written as \\xHH, so that
/// no escape sequence reaches the terminal.
[[nodiscard]] std::string escape_controls(std::string_view text, LineBreaks line_breaks);

/// The same error or warning, with every parameter escaped, line breaks included.
[[nodiscard]] core::Error displayable(const core::Error& error);
[[nodiscard]] core::Warning displayable(const core::Warning& warning);

} // namespace kpb::cli
