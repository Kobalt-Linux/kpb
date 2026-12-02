// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>

#include "core/expected.hpp"
#include "package/archive_entry_to_write.hpp"

struct archive;

namespace kpb::package {

/// Writes a pax tar compressed with zstd, with libarchive. This is the only code
/// that touches the libarchive writing API (D61). Move-only.
///
/// The zstd frame carries its content checksum (D53).
class ArchiveWriter {
public:
    /// Creates `file`, compressing at `compression_level` with every available core.
    [[nodiscard]] static core::Expected<ArchiveWriter> create(const std::filesystem::path& file,
                                                              int compression_level);

    /// Starts an entry. A file's data follows with write_data().
    [[nodiscard]] core::Expected<void> add_entry(const ArchiveEntryToWrite& entry);

    [[nodiscard]] core::Expected<void> write_data(std::span<const std::uint8_t> data);

    /// Finishes the archive. Until this succeeds the file is incomplete.
    [[nodiscard]] core::Expected<void> close();

private:
    struct Freer {
        void operator()(archive* handle) const noexcept;
    };

    ArchiveWriter(std::filesystem::path file, std::unique_ptr<archive, Freer> handle) noexcept;

    [[nodiscard]] core::Error archive_error() const;

    std::filesystem::path file_;
    std::unique_ptr<archive, Freer> handle_;
};

} // namespace kpb::package
