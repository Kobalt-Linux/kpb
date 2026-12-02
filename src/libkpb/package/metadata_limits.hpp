// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string_view>

namespace kpb::package {

// Names and largest accepted sizes of the metadata entries (docs/spec/pacote.md,
// D85). The reader refuses anything larger, and the writer never produces it.

inline constexpr std::string_view info_entry_name = ".KPKGINFO";
inline constexpr std::string_view manifest_entry_name = ".FILES";
inline constexpr std::string_view install_entry_name = ".INSTALL";

inline constexpr std::uint64_t mebibyte = std::uint64_t{1024} * 1024;
inline constexpr std::uint64_t max_info_size = 1 * mebibyte;
inline constexpr std::uint64_t max_install_size = 1 * mebibyte;
inline constexpr std::uint64_t max_manifest_size = 64 * mebibyte;

} // namespace kpb::package
