// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "config/config_file_parser.hpp"
#include "core/expected.hpp"

namespace kpb::config {

/// The OPTIONS key: each switch it names is set, the others stay empty.
struct BuildOptionDefaults {
    std::optional<bool> strip;
    std::optional<bool> check;
    std::optional<bool> docs;
    std::optional<bool> staticlibs;
    std::optional<bool> autodeps;
};

/// build.conf (D149). Keys a file leaves out stay empty, so that the user's
/// file can override the system's key by key and defaults fill the rest (D150).
struct BuildConfig {
    std::optional<std::string> cflags;
    std::optional<std::string> cxxflags;
    std::optional<std::string> ldflags;
    std::optional<std::string> makeflags;
    std::optional<std::filesystem::path> build_root;          ///< BUILDDIR
    std::optional<std::filesystem::path> package_destination; ///< PKGDEST
    std::optional<std::filesystem::path> source_cache;        ///< SRCDEST
    std::optional<std::string> packager;
    std::optional<int> compression_level; ///< COMPRESSION_LEVEL, 1 to 22.
    BuildOptionDefaults options;          ///< OPTIONS
};

/// Reads a build.conf. Paths must be absolute; PACKAGER must be one line of
/// text; OPTIONS uses the syntax of the KPBUILD `options` array, separated by
/// spaces. A bad value is ConfigInvalidValue.
[[nodiscard]] core::Expected<BuildConfig> parse_build_config(const ConfigSource& source);

/// Puts `overlay` over `config`: each key `overlay` sets wins (D150).
void apply_overlay(BuildConfig& config, const BuildConfig& overlay);

} // namespace kpb::config
