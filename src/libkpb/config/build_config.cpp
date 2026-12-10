// SPDX-License-Identifier: GPL-3.0-or-later
#include "config/build_config.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <string_view>
#include <vector>

namespace kpb::config {

namespace {

constexpr std::array<std::string_view, 10> known_keys = {
    "CFLAGS", "CXXFLAGS", "LDFLAGS",  "MAKEFLAGS",         "BUILDDIR",
    "PKGDEST", "SRCDEST", "PACKAGER", "COMPRESSION_LEVEL", "OPTIONS"};

constexpr int lowest_level = 1;
constexpr int highest_level = 22;

std::unexpected<core::Error> invalid(const ConfigSource& source, std::string_view key,
                                     std::string_view value) {
    return std::unexpected(core::Error(core::ErrorCode::ConfigInvalidValue,
                                       {std::string(source.file_name), std::string(key),
                                        std::string(value)}));
}

bool is_one_line(std::string_view text) noexcept {
    return std::ranges::none_of(text, [](char character) {
        return static_cast<unsigned char>(character) < 0x20 || character == 0x7f;
    });
}

/// Reads one word of OPTIONS; false if it is unknown or repeats a switch.
bool read_option(BuildOptionDefaults& options, std::string_view word) {
    const bool enabled = !word.starts_with('!');
    if (!enabled) {
        word.remove_prefix(1);
    }
    const std::array<std::pair<std::string_view, std::optional<bool>*>, 5> switches = {{
        {"strip", &options.strip},
        {"check", &options.check},
        {"docs", &options.docs},
        {"staticlibs", &options.staticlibs},
        {"autodeps", &options.autodeps},
    }};
    const auto* found = std::ranges::find(switches, word, &decltype(switches)::value_type::first);
    if (found == switches.end() || found->second->has_value()) {
        return false;
    }
    *found->second = enabled;
    return true;
}

std::optional<BuildOptionDefaults> read_options(std::string_view text) {
    BuildOptionDefaults options;
    while (!text.empty()) {
        const auto start = text.find_first_not_of(" \t");
        if (start == std::string_view::npos) {
            break;
        }
        text.remove_prefix(start);
        const auto end = text.find_first_of(" \t");
        if (!read_option(options, text.substr(0, end))) {
            return std::nullopt;
        }
        text = end == std::string_view::npos ? std::string_view{} : text.substr(end);
    }
    return options;
}

std::optional<int> read_level(std::string_view text) {
    int level = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), level);
    if (error != std::errc{} || end != text.data() + text.size() || level < lowest_level ||
        level > highest_level) {
        return std::nullopt;
    }
    return level;
}

/// Reads one key into `config`; false if its value is invalid.
bool store(BuildConfig& config, std::string_view key, const std::string& value) {
    if (!is_one_line(value)) {
        return false;
    }
    const std::array<std::pair<std::string_view, std::optional<std::string>*>, 5> texts = {{
        {"CFLAGS", &config.cflags},
        {"CXXFLAGS", &config.cxxflags},
        {"LDFLAGS", &config.ldflags},
        {"MAKEFLAGS", &config.makeflags},
        {"PACKAGER", &config.packager},
    }};
    for (const auto& [name, target] : texts) {
        if (name == key) {
            *target = value;
            return true;
        }
    }
    const std::array<std::pair<std::string_view, std::optional<std::filesystem::path>*>, 3>
        paths = {{
            {"BUILDDIR", &config.build_root},
            {"PKGDEST", &config.package_destination},
            {"SRCDEST", &config.source_cache},
        }};
    for (const auto& [name, target] : paths) {
        if (name == key) {
            *target = std::filesystem::path(value);
            return target->value().is_absolute();
        }
    }
    if (key == "COMPRESSION_LEVEL") {
        config.compression_level = read_level(value);
        return config.compression_level.has_value();
    }
    const auto options = read_options(value); // OPTIONS
    if (options) {
        config.options = *options;
    }
    return options.has_value();
}

template <typename T> void take(std::optional<T>& target, const std::optional<T>& overlay) {
    if (overlay) {
        target = overlay;
    }
}

} // namespace

core::Expected<BuildConfig> parse_build_config(const ConfigSource& source) {
    const auto values = parse_config(source, known_keys);
    if (!values) {
        return std::unexpected(values.error());
    }
    BuildConfig config;
    for (const auto& [key, value] : *values) {
        if (!store(config, key, value)) {
            return invalid(source, key, value);
        }
    }
    return config;
}

void apply_overlay(BuildConfig& config, const BuildConfig& overlay) {
    BuildConfig& merged = config;
    take(merged.cflags, overlay.cflags);
    take(merged.cxxflags, overlay.cxxflags);
    take(merged.ldflags, overlay.ldflags);
    take(merged.makeflags, overlay.makeflags);
    take(merged.build_root, overlay.build_root);
    take(merged.package_destination, overlay.package_destination);
    take(merged.source_cache, overlay.source_cache);
    take(merged.packager, overlay.packager);
    take(merged.compression_level, overlay.compression_level);
    take(merged.options.strip, overlay.options.strip);
    take(merged.options.check, overlay.options.check);
    take(merged.options.docs, overlay.options.docs);
    take(merged.options.staticlibs, overlay.options.staticlibs);
    take(merged.options.autodeps, overlay.options.autodeps);
}

} // namespace kpb::config
