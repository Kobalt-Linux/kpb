// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <compare>

#include "version/version.hpp"

namespace kpb::version {

/// Orders two versions by epoch, then pkgver, then pkgrel (docs/spec/versoes.md).
///
/// When either side has no pkgrel (a constraint such as "glibc>=2.40"), the
/// pkgrel is left out of the comparison.
[[nodiscard]] std::weak_ordering compare(const Version& left, const Version& right);

} // namespace kpb::version
