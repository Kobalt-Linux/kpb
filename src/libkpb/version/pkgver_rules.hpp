// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace kpb::version {

/// True for the characters that only mark a division between pkgver segments.
[[nodiscard]] bool is_pkgver_separator(char character) noexcept;

/// Checks the pkgver syntax (docs/spec/versoes.md, D49, D55): only [A-Za-z0-9._],
/// starting and ending with a letter or digit, with no consecutive separators.
[[nodiscard]] bool is_valid_pkgver(std::string_view text) noexcept;

} // namespace kpb::version
