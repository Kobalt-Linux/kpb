// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings_loader.hpp"

#include <cerrno>
#include <cstdlib>
#include <string>

#include <pwd.h>
#include <unistd.h>

#include "config/build_config.hpp"
#include "config/config_file.hpp"
#include "config/general_config.hpp"
#include "install_paths.hpp"
#include "transaction/host_architecture.hpp"

namespace kpb::cli {

namespace {

constexpr std::string_view default_build_root = "/var/tmp";
constexpr std::string_view root_package_destination = "/var/cache/kpb/pkg";
constexpr std::string_view root_source_cache = "/var/cache/kpb/src";

/// An absolute directory from the environment, or `fallback` under the home.
std::filesystem::path xdg_directory(const char* variable, std::string_view fallback) {
    // NOLINTNEXTLINE(concurrency-mt-unsafe): read once, before any thread starts.
    if (const char* value = std::getenv(variable);
        value != nullptr && std::filesystem::path(value).is_absolute()) {
        return value;
    }
    std::filesystem::path home;
    // NOLINTNEXTLINE(concurrency-mt-unsafe): as above.
    if (const char* value = std::getenv("HOME"); value != nullptr && *value != '\0') {
        home = value;
    } else if (const passwd* entry = ::getpwuid(::getuid()); entry != nullptr) {
        home = entry->pw_dir;
    }
    return home / fallback;
}

/// Reads one build.conf; a missing file sets nothing.
core::Expected<config::BuildConfig> read_build_config(const std::filesystem::path& file) {
    auto text = config::read_config_file(file);
    if (!text) {
        return std::unexpected(text.error());
    }
    if (!*text) {
        return config::BuildConfig{};
    }
    const std::string name = file.string();
    return config::parse_build_config({.file_name = name, .text = **text});
}

package::PackageOptions package_options(const config::BuildOptionDefaults& options) {
    return {.strip = options.strip.value_or(true),
            .docs = options.docs.value_or(true),
            .staticlibs = options.staticlibs.value_or(true),
            .autodeps = options.autodeps.value_or(true)};
}

build::BuildSettings to_settings(const config::BuildConfig& config, const Identity& identity) {
    const std::filesystem::path package_destination =
        identity.is_root ? std::filesystem::path(root_package_destination)
                         : identity.working_directory;
    const std::filesystem::path source_cache = identity.is_root
                                                   ? std::filesystem::path(root_source_cache)
                                                   : identity.cache_home / "kpb" / "src";
    return {
        .build_root = config.build_root.value_or(default_build_root),
        .package_destination = config.package_destination.value_or(package_destination),
        .source_cache = config.source_cache.value_or(source_cache),
        .libexec_directory = libexec_directory,
        .system_root = "/", // D130
        .machine = transaction::host_architecture(),
        .build_user = "kpb-user",
        .flags = {.cflags = config.cflags.value_or(""),
                  .cxxflags = config.cxxflags.value_or(""),
                  .ldflags = config.ldflags.value_or(""),
                  .makeflags = config.makeflags.value_or("")},
        .packager = config.packager,
        .compression_level = config.compression_level.value_or(package::default_compression_level),
        .default_options = package_options(config.options),
        .default_check = config.options.check.value_or(true),
    };
}

} // namespace

Identity current_identity() {
    std::error_code error;
    std::filesystem::path working_directory = std::filesystem::current_path(error);
    return {.is_root = ::geteuid() == 0,
            .working_directory = error ? std::filesystem::path(".") : working_directory,
            .cache_home = xdg_directory("XDG_CACHE_HOME", ".cache"),
            .config_home = xdg_directory("XDG_CONFIG_HOME", ".config")};
}

core::Expected<void> check_general_config(const ConfigLocations& locations) {
    const std::filesystem::path file =
        locations.general_file.value_or(locations.system_directory / "kpb.conf");
    auto text = config::read_config_file(file);
    if (!text) {
        return std::unexpected(text.error());
    }
    if (!*text) {
        if (locations.general_file) {
            return std::unexpected(core::Error(core::ErrorCode::FileOpenFailed,
                                               {file.string(), std::to_string(ENOENT)}));
        }
        return {};
    }
    const std::string name = file.string();
    return config::parse_general_config({.file_name = name, .text = **text})
        .transform([](const config::GeneralConfig&) {});
}

core::Expected<build::BuildSettings> load_build_settings(const ConfigLocations& locations,
                                                         const Identity& identity) {
    auto merged = read_build_config(locations.system_directory / "build.conf");
    if (!merged) {
        return std::unexpected(merged.error());
    }
    if (!identity.is_root) {
        auto user = read_build_config(identity.config_home / "kpb" / "build.conf");
        if (!user) {
            return std::unexpected(user.error());
        }
        config::apply_overlay(*merged, *user);
    }
    return to_settings(*merged, identity);
}

} // namespace kpb::cli
