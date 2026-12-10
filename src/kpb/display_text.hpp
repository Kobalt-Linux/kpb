// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <string_view>

#include "core/error.hpp"
#include "core/warning.hpp"

namespace kpb::cli {

/// Whether line breaks and tabs may stay as they are.
enum class LineBreaks : bool { Escaped, Kept };

/// Text that may come from a package, a recipe or the disk, made safe for a
/// terminal (D187): C0 controls, DEL and the C1 controls (U+0080 to U+009F) are
/// written as \\xHH, so that no escape sequence reaches the terminal.
[[nodiscard]] std::string escape_controls(std::string_view text, LineBreaks line_breaks);

/// The same error or warning, with every parameter escaped, line breaks included.
[[nodiscard]] core::Error displayable(const core::Error& error);
[[nodiscard]] core::Warning displayable(const core::Warning& warning);

} // namespace kpb::cli
