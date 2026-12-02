// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/build_directory_references.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

#include "fs/file_reader.hpp"

namespace kpb::package {

namespace {

constexpr std::size_t search_buffer_size = std::size_t{64} * 1024;

/// Searches a file for `needle`, reading it in chunks. The tail of each chunk is
/// kept so that a match split across two chunks is still found.
core::Expected<bool> file_contains(const std::filesystem::path& file, std::string_view needle) {
    auto reader = fs::FileReader::open(file);
    if (!reader) {
        return std::unexpected(reader.error());
    }

    std::array<std::uint8_t, search_buffer_size> buffer{};
    std::string window;
    while (true) {
        const auto read = reader->read(buffer);
        if (!read) {
            return std::unexpected(read.error());
        }
        if (*read == 0) {
            return false;
        }
        window.append(reinterpret_cast<const char*>(buffer.data()), *read);
        if (window.find(needle) != std::string::npos) {
            return true;
        }
        const std::size_t keep = std::min(window.size(), needle.size() - 1);
        window.erase(0, window.size() - keep);
    }
}

} // namespace

core::Expected<std::vector<core::Warning>>
find_build_directory_references(const std::filesystem::path& root,
                                std::span<const ManifestEntry> manifest,
                                const std::filesystem::path& build_directory) {
    std::vector<core::Warning> warnings;
    const std::string needle = build_directory.string();
    if (needle.empty()) {
        return warnings;
    }

    for (const ManifestEntry& entry : manifest) {
        if (entry.type != EntryType::File) {
            continue;
        }
        const auto found = file_contains(root / entry.path, needle);
        if (!found) {
            return std::unexpected(found.error());
        }
        if (*found) {
            warnings.emplace_back(core::WarningCode::BuildDirectoryReference,
                                  std::vector<std::string>{entry.path});
        }
    }
    return warnings;
}

} // namespace kpb::package
