// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

namespace kpb::cli {

// Where the installed KPB finds its parts, from the CMake install prefix.

/// kpbuild-dump and kpbuild-run (docs/arquitetura.md, section 3).
inline constexpr std::string_view libexec_directory = KPB_LIBEXEC_DIR;
/// The gettext catalogs (D59).
inline constexpr std::string_view locale_directory = KPB_LOCALE_DIR;
/// kpb.conf and build.conf of the running system (D150).
inline constexpr std::string_view config_directory = KPB_CONFIG_DIR;
inline constexpr std::string_view kpb_version = KPB_VERSION;

} // namespace kpb::cli
