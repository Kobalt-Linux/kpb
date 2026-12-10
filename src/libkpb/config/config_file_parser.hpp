// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <map>
#include <span>
#include <string>
#include <string_view>

#include "core/expected.hpp"

namespace kpb::config {

/// The values of a configuration file, by key.
using ConfigValues = std::map<std::string, std::string, std::less<>>;

/// A configuration file to read: its name, used only in errors, and its text.
struct ConfigSource {
    std::string_view file_name;
    std::string_view text;
};

/// Reads "KEY = value" lines (D148). Blank lines and lines starting with '#'
/// (after spaces) are skipped. The key is made of A-Z, 0-9 and '_'; the value
/// is the rest of the line, with the spaces around it removed and no quoting.
///
/// Fails with ConfigInvalidLine, ConfigUnknownKey (a key not in `known_keys`)
/// or ConfigDuplicateKey.
[[nodiscard]] core::Expected<ConfigValues> parse_config(const ConfigSource& source,
                                                        std::span<const std::string_view> known_keys);

} // namespace kpb::config
