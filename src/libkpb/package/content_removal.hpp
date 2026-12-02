// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"

namespace kpb::package {

/// Removes usr/share/doc and usr/share/info from a package root (`!docs`).
[[nodiscard]] core::Expected<void> remove_documentation(const std::filesystem::path& root);

/// Removes every libfoo.a that has a libfoo.so (file or symlink) next to it
/// (`!staticlibs`, D90). Static-only libraries are kept.
[[nodiscard]] core::Expected<void>
remove_shadowed_static_libraries(const std::filesystem::path& root);

} // namespace kpb::package
