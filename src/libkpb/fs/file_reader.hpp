// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>

#include "core/expected.hpp"
#include "fs/file_descriptor.hpp"

namespace kpb::fs {

/// Reads a regular file in chunks. Opening never follows a symlink, so a path
/// swapped for a link between two checks cannot redirect the read. Move-only.
class FileReader {
public:
    [[nodiscard]] static core::Expected<FileReader> open(const std::filesystem::path& file);
    /// Reads from a file already open; `file` names it in errors.
    [[nodiscard]] static FileReader adopt(std::filesystem::path file, FileDescriptor descriptor);

    /// Fills `buffer` as far as possible. Returns how many bytes were read; 0
    /// means the end of the file.
    [[nodiscard]] core::Expected<std::size_t> read(std::span<std::uint8_t> buffer);

private:
    FileReader(std::filesystem::path file, FileDescriptor descriptor) noexcept;

    std::filesystem::path file_;
    FileDescriptor descriptor_;
};

} // namespace kpb::fs
