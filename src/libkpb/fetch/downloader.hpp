// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <functional>
#include <string>

#include "core/expected.hpp"

namespace kpb::fetch {

/// Writes what `url` points to into `destination`, a new file. The fetcher
/// checks the hash afterwards, so a downloader only has to transfer bytes.
using Downloader = std::function<core::Expected<void>(const std::string& url,
                                                      const std::filesystem::path& destination)>;

} // namespace kpb::fetch
