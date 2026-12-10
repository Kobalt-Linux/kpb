// SPDX-License-Identifier: GPL-3.0-or-later
#include "config/config_file_parser.hpp"

#include <algorithm>
#include <vector>



namespace kpb::config {

namespace {

constexpr std::string_view blanks = " \t";

std::string_view trimmed(std::string_view text) noexcept {
    const auto start = text.find_first_not_of(blanks);
    if (start == std::string_view::npos) {
        return {};
    }
    const auto end = text.find_last_not_of(blanks);
    return text.substr(start, end - start + 1);
}

bool is_key(std::string_view key) noexcept {
    return !key.empty() && std::ranges::all_of(key, [](char character) {
        return (character >= 'A' && character <= 'Z') || (character >= '0' && character <= '9') ||
               character == '_';
    });
}

std::unexpected<core::Error> line_error(core::ErrorCode code, const ConfigSource& source,
                                        std::size_t line, std::string_view key = {}) {
    std::vector<std::string> params = {std::string(source.file_name), std::to_string(line)};
    if (!key.empty()) {
        params.emplace_back(key);
    }
    return std::unexpected(core::Error(code, std::move(params)));
}

} // namespace

core::Expected<ConfigValues> parse_config(const ConfigSource& source,
                                          std::span<const std::string_view> known_keys) {
    ConfigValues values;
    std::string_view rest = source.text;
    for (std::size_t number = 1; !rest.empty(); ++number) {
        const auto end = rest.find('\n');
        const std::string_view line = trimmed(rest.substr(0, end));
        rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
        if (line.empty() || line.starts_with('#')) {
            continue;
        }

        const auto equals = line.find('=');
        const std::string_view key =
            equals == std::string_view::npos ? std::string_view{} : trimmed(line.substr(0, equals));
        if (!is_key(key)) {
            return line_error(core::ErrorCode::ConfigInvalidLine, source, number);
        }
        if (std::ranges::find(known_keys, key) == known_keys.end()) {
            return line_error(core::ErrorCode::ConfigUnknownKey, source, number, key);
        }
        if (!values.emplace(std::string(key), std::string(trimmed(line.substr(equals + 1))))
                 .second) {
            return line_error(core::ErrorCode::ConfigDuplicateKey, source, number, key);
        }
    }
    return values;
}

} // namespace kpb::config
