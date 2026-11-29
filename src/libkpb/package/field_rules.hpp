// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace kpb::package {

// Syntax of the values stored in .KPKGINFO and .FILES (docs/spec/pacote.md).

/// A path inside a package (D53): relative, without a leading or trailing '/',
/// without empty, "." or ".." components, valid UTF-8 and with no control characters.
[[nodiscard]] bool is_valid_package_path(std::string_view path) noexcept;

/// The parent directory of a package path, or an empty view for a top-level entry.
[[nodiscard]] std::string_view parent_of(std::string_view path) noexcept;

/// A user or group name, with the sysusers.d rule [a-z_][a-z0-9_-]* (D82).
[[nodiscard]] bool is_valid_account_name(std::string_view name) noexcept;

/// An architecture, [a-z0-9_]+ (D81).
[[nodiscard]] bool is_valid_arch(std::string_view arch) noexcept;

/// One SPDX license identifier, [A-Za-z0-9.+-]+, including LicenseRef-* (D81).
[[nodiscard]] bool is_valid_license_id(std::string_view license) noexcept;

/// Free text kept on one line: non-empty, valid UTF-8, no control characters.
[[nodiscard]] bool is_valid_single_line_text(std::string_view text) noexcept;

} // namespace kpb::package
