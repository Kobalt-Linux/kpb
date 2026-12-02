// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>

#include "core/expected.hpp"
#include "package/archive_entry_header.hpp"

struct archive;

namespace kpb::package {

/// Reads a .kpkg.tar.zst one entry at a time, with libarchive. This is the only
/// code that touches the libarchive reading API (D61). Move-only.
///
/// Every header is checked against the container rules: zstd compression and a
/// tar variant readable as pax (D53, D83).
class ArchiveReader {
public:
    [[nodiscard]] static core::Expected<ArchiveReader> open(const std::filesystem::path& file);

    /// The next header, or nothing at the end of the archive.
    [[nodiscard]] core::Expected<std::optional<ArchiveEntryHeader>> next_header();

    /// Reads the data of the current entry into `buffer`. Returns how many bytes
    /// were read; 0 means the entry has no more data.
    [[nodiscard]] core::Expected<std::size_t> read_data(std::span<std::uint8_t> buffer);

private:
    struct Closer {
        void operator()(archive* handle) const noexcept;
    };

    ArchiveReader(std::filesystem::path file, std::unique_ptr<archive, Closer> handle) noexcept;

    [[nodiscard]] core::Expected<void> check_container() const;
    [[nodiscard]] core::Error archive_error() const;

    std::filesystem::path file_;
    std::unique_ptr<archive, Closer> handle_;
};

} // namespace kpb::package
