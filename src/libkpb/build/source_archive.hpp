// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "core/expected.hpp"
#include "fetch/fetched_source.hpp"

namespace kpb::build {

/// Whether a source is extracted automatically (docs/spec/kpbuild.md): its name
/// ends in .tar.<something>, .tgz or .zip.
[[nodiscard]] bool is_extractable_archive(std::string_view name) noexcept;

/// Extracts the file of `source` into `destination`, which must exist. Tar (any
/// compression libarchive reads) and zip are accepted.
///
/// The archive comes from the internet, so every entry path must be relative
/// and free of ".." components, and nothing is written through a symlink.
/// Owners are not restored; modes and mtimes are. Fails with
/// SourceExtractionFailed, naming the source.
[[nodiscard]] core::Expected<void> extract_archive(const fetch::FetchedSource& source,
                                                   const std::filesystem::path& destination);

} // namespace kpb::build
