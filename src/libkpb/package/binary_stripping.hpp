// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"

namespace kpb::package {

/// Runs strip(1) on every binary of a package root, with the makepkg options
/// (D89): --strip-all for executables, --strip-unneeded for shared libraries and
/// --strip-debug for static libraries (ar archives). Relocatable ELF such as .o
/// and .ko is left alone (D94), and so are other files, symlinks and
/// unreadable ELF.
[[nodiscard]] core::Expected<void> strip_binaries(const std::filesystem::path& root);

} // namespace kpb::package
