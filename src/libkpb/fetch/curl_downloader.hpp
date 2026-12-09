// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "fetch/downloader.hpp"

namespace kpb::fetch {

/// The Downloader that builds use: libcurl (D40, D125), the only code that
/// touches the libcurl API.
///
/// - https, http and ftp only, for the URL and for every redirect; at most 10
///   redirects (D138);
/// - TLS certificates are always verified against the system's CAs (D139);
/// - 30 s to connect; a transfer slower than 1 byte/s for 60 s is aborted,
///   with no limit on the whole download (D140);
/// - an HTTP status of 400 or more is a failure (D141);
/// - User-Agent "kpb/<version>"; the caller's proxy variables are honoured (D144, D145).
///
/// The destination must not exist; it is created with mode 0644. On failure it
/// is removed and SourceDownloadFailed carries the URL and libcurl's message (D143).
[[nodiscard]] Downloader curl_downloader();

} // namespace kpb::fetch
