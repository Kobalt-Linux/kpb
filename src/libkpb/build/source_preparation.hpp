// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>

#include "core/expected.hpp"
#include "fetch/fetched_source.hpp"

namespace kpb::build {

/// Fills $srcdir with the sources (D126): each one gets a symlink
/// "$srcdir/<name>" to its checked file, and the archives not in `noextract`
/// are extracted there, in order.
///
/// Fails with FileWriteFailed if a link cannot be made, or with the errors of
/// extract_archive().
[[nodiscard]] core::Expected<void> prepare_sources(std::span<const fetch::FetchedSource> sources,
                                                   const std::filesystem::path& source_directory);

} // namespace kpb::build
