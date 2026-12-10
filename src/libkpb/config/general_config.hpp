// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "config/config_file_parser.hpp"
#include "core/expected.hpp"

namespace kpb::config {

/// kpb.conf (D149). It has no keys in the 1st milestone: repositories,
/// architecture and cache come later. The file is still read, so that
/// `--config` already works and a key that is not supported yet is reported.
struct GeneralConfig {};

/// Reads a kpb.conf: any key is ConfigUnknownKey for now.
[[nodiscard]] core::Expected<GeneralConfig> parse_general_config(const ConfigSource& source);

} // namespace kpb::config
