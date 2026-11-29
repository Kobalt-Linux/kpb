// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace kpb::version {

/// Prefix of the library names generated from ELF SONAMEs (D37).
inline constexpr std::string_view shared_object_prefix = "so:";

/// Checks the pkgname rule, [a-z0-9][a-z0-9._-]* (D51). Virtual names follow it too.
[[nodiscard]] bool is_valid_package_name(std::string_view name) noexcept;

/// Checks a name used in constraints and provides (docs/spec/versoes.md, D69): a
/// package or virtual name, or "so:" followed by a non-empty [A-Za-z0-9._+-] soname.
[[nodiscard]] bool is_valid_relation_name(std::string_view name) noexcept;

} // namespace kpb::version
