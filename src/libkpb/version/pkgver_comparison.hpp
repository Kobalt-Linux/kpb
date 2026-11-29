// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <compare>
#include <string_view>

namespace kpb::version {

/// Compares two pkgver strings with the rpmvercmp algorithm used by pacman,
/// without the '~' rule (docs/spec/versoes.md, D55).
///
/// The result is a weak ordering because different strings can be equivalent
/// ("1.0" and "1_0"). Both arguments must satisfy is_valid_pkgver().
[[nodiscard]] std::weak_ordering compare_pkgver(std::string_view left, std::string_view right);

} // namespace kpb::version
