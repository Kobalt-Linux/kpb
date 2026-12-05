// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/source_preparation.hpp"

#include <string>
#include <system_error>

#include "build/source_archive.hpp"

namespace kpb::build {

namespace {

core::Expected<void> link_source(const fetch::FetchedSource& source,
                                 const std::filesystem::path& source_directory) {
    const std::filesystem::path link = source_directory / source.name;
    std::error_code error;
    std::filesystem::create_symlink(std::filesystem::absolute(source.file), link, error);
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::FileWriteFailed,
                                           {link.string(), std::to_string(error.value())}));
    }
    return {};
}

} // namespace

core::Expected<void> prepare_sources(std::span<const fetch::FetchedSource> sources,
                                     const std::filesystem::path& source_directory) {
    for (const fetch::FetchedSource& source : sources) {
        if (auto linked = link_source(source, source_directory); !linked) {
            return linked;
        }
    }
    for (const fetch::FetchedSource& source : sources) {
        if (!source.extract || !is_extractable_archive(source.name)) {
            continue;
        }
        if (auto extracted = extract_archive(source, source_directory);
            !extracted) {
            return extracted;
        }
    }
    return {};
}

} // namespace kpb::build
