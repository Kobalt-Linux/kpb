// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/source_preparation.hpp"

#include <string>
#include <system_error>

#include "build/source_archive.hpp"

namespace kpb::build {

namespace {

/// A copy, not a link: what the recipe does to $srcdir/<name> never reaches
/// the cache or the recipe directory (D193).
core::Expected<void> copy_source(const fetch::FetchedSource& source,
                                 const std::filesystem::path& source_directory) {
    const std::filesystem::path copy = source_directory / source.name;
    std::error_code error;
    std::filesystem::copy_file(source.file, copy, std::filesystem::copy_options::none, error);
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::FileWriteFailed,
                                           {copy.string(), std::to_string(error.value())}));
    }
    return {};
}

} // namespace

core::Expected<void> prepare_sources(std::span<const fetch::FetchedSource> sources,
                                     const std::filesystem::path& source_directory) {
    for (const fetch::FetchedSource& source : sources) {
        if (auto copied = copy_source(source, source_directory); !copied) {
            return copied;
        }
    }
    for (const fetch::FetchedSource& source : sources) {
        if (!source.extract || !is_extractable_archive(source.name)) {
            continue;
        }
        if (auto extracted = extract_archive(source, source_directory); !extracted) {
            return extracted;
        }
    }
    return {};
}

} // namespace kpb::build
