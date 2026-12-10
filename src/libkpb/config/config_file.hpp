// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "core/expected.hpp"

namespace kpb::config {

/// The text of a configuration file, or nothing if it does not exist: a
/// missing file means the defaults (D148). Any other failure is FileReadFailed.
[[nodiscard]] core::Expected<std::optional<std::string>>
read_config_file(const std::filesystem::path& file);

} // namespace kpb::config
