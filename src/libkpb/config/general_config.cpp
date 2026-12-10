// SPDX-License-Identifier: GPL-3.0-or-later
#include "config/general_config.hpp"

#include <span>
#include <string_view>

namespace kpb::config {

core::Expected<GeneralConfig> parse_general_config(const ConfigSource& source) {
    return parse_config(source, std::span<const std::string_view>{}).transform([](const auto&) {
        return GeneralConfig{};
    });
}

} // namespace kpb::config
