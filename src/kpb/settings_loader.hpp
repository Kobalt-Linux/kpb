// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>

#include "build/build_settings.hpp"
#include "core/expected.hpp"

namespace kpb::cli {

/// Who runs kpb, as far as the configuration cares (D35, D150).
struct Identity {
    bool is_root = false;
    std::filesystem::path working_directory;
    std::filesystem::path cache_home;  ///< $XDG_CACHE_HOME or ~/.cache
    std::filesystem::path config_home; ///< $XDG_CONFIG_HOME or ~/.config
};

/// Where the configuration files are.
struct ConfigLocations {
    std::filesystem::path system_directory;            ///< /etc/kpb of the running system (D150).
    std::optional<std::filesystem::path> general_file; ///< --config
};

/// The identity of the running process, from its environment.
[[nodiscard]] Identity current_identity();

/// Reads kpb.conf, or the --config file, which must then exist (D149, D150).
[[nodiscard]] core::Expected<void> check_general_config(const ConfigLocations& locations);

/// The build settings: build.conf of the system, the user's build.conf over it
/// when not root (D150), and the defaults of D33 and D35 for what neither sets.
[[nodiscard]] core::Expected<build::BuildSettings>
load_build_settings(const ConfigLocations& locations, const Identity& identity);

} // namespace kpb::cli
