// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/build_environment.hpp"

#include <limits>
#include <string_view>

#include "core/number_parsing.hpp"

namespace kpb::build {

namespace {

constexpr std::string_view epoch_prefix = "SOURCE_DATE_EPOCH=";

bool is_inherited(std::string_view entry) noexcept {
    return entry.starts_with("PATH=") || entry.starts_with("LANG=") || entry.starts_with("LC_");
}

std::string variable(std::string_view name, const std::filesystem::path& value) {
    return std::string(name) + "=" + value.string();
}

} // namespace

std::vector<std::string> recipe_environment(const EnvironmentInputs& inputs) {
    std::vector<std::string> environment;
    for (const std::string& entry : inputs.caller) {
        if (is_inherited(entry)) {
            environment.push_back(entry);
        }
    }
    environment.push_back("CARCH=" + inputs.settings.machine);
    environment.push_back(variable("startdir", inputs.directory.recipe()));
    return environment;
}

std::vector<std::string> phase_environment(const EnvironmentInputs& inputs) {
    std::vector<std::string> environment = recipe_environment(inputs);
    const CompilerFlags& flags = inputs.settings.flags;
    environment.insert(environment.end(),
                       {variable("srcdir", inputs.directory.sources()),
                        variable("pkgdir", inputs.directory.package_root()),
                        variable("HOME", inputs.directory.home()), "CFLAGS=" + flags.cflags,
                        "CXXFLAGS=" + flags.cxxflags, "LDFLAGS=" + flags.ldflags,
                        "MAKEFLAGS=" + flags.makeflags,
                        std::string(epoch_prefix) + std::to_string(inputs.source_date_epoch)});
    return environment;
}

std::int64_t source_date_epoch(std::span<const std::string> caller, std::int64_t now) {
    for (const std::string& entry : caller) {
        if (!entry.starts_with(epoch_prefix)) {
            continue;
        }
        const auto value =
            core::parse_decimal_uint64(std::string_view(entry).substr(epoch_prefix.size()));
        if (value &&
            *value <= static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
            return static_cast<std::int64_t>(*value);
        }
    }
    return now;
}

} // namespace kpb::build
