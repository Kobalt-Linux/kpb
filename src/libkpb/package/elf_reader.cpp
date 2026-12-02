// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/elf_reader.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <fstream>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace kpb::package {

namespace {

// Values from the ELF specification (System V gABI).
constexpr std::array<std::uint8_t, 4> elf_magic = {0x7F, 'E', 'L', 'F'};
constexpr std::uint8_t class_32 = 1;
constexpr std::uint8_t class_64 = 2;
constexpr std::uint8_t data_little_endian = 1;
constexpr std::uint8_t data_big_endian = 2;
constexpr std::uint64_t type_executable = 2; // ET_EXEC
constexpr std::uint64_t type_shared = 3;     // ET_DYN
constexpr std::uint64_t segment_load = 1;    // PT_LOAD
constexpr std::uint64_t segment_dynamic = 2; // PT_DYNAMIC
constexpr std::uint64_t segment_interp = 3;  // PT_INTERP
constexpr std::uint64_t tag_null = 0;        // DT_NULL
constexpr std::uint64_t tag_needed = 1;      // DT_NEEDED
constexpr std::uint64_t tag_strtab = 5;      // DT_STRTAB
constexpr std::uint64_t tag_soname = 14;     // DT_SONAME

// Guards against absurd values in a malformed file.
constexpr std::uint64_t max_program_headers = 4096;
constexpr std::uint64_t max_dynamic_entries = 65536;
constexpr std::size_t max_name_length = 4096;

struct Segment {
    std::uint64_t type = 0;
    std::uint64_t offset = 0;
    std::uint64_t address = 0;
    std::uint64_t file_size = 0;
};

/// Random access to an ELF file with bounds checks, in its own word size and
/// byte order. Every read returns nothing instead of going past the end.
class ElfFile {
public:
    ElfFile(std::ifstream stream, std::uint64_t size, bool is_64_bit, bool is_little_endian)
        : stream_(std::move(stream)), size_(size), is_64_bit_(is_64_bit),
          is_little_endian_(is_little_endian) {}

    [[nodiscard]] bool is_64_bit() const noexcept { return is_64_bit_; }

    /// An unsigned integer of `width` bytes (2, 4 or 8) at `offset`.
    std::optional<std::uint64_t> read_unsigned(std::uint64_t offset, std::size_t width) {
        std::array<std::uint8_t, 8> bytes{};
        if (!read_bytes(offset, std::span(bytes).first(width))) {
            return std::nullopt;
        }
        std::uint64_t value = 0;
        for (std::size_t index = 0; index < width; ++index) {
            const std::size_t position = is_little_endian_ ? width - 1 - index : index;
            value = (value << 8U) | bytes.at(position);
        }
        return value;
    }

    /// A word: 4 bytes in 32-bit files, 8 in 64-bit ones.
    std::optional<std::uint64_t> read_word(std::uint64_t offset) {
        return read_unsigned(offset, is_64_bit_ ? 8 : 4);
    }

    /// A NUL-terminated string at `offset`, which must end before the end of the file.
    std::optional<std::string> read_string(std::uint64_t offset) {
        std::string text;
        for (std::uint64_t position = offset; position < size_; ++position) {
            std::array<std::uint8_t, 1> byte{};
            if (!read_bytes(position, byte) || text.size() > max_name_length) {
                return std::nullopt;
            }
            if (byte[0] == 0) {
                return text;
            }
            text += static_cast<char>(byte[0]);
        }
        return std::nullopt;
    }

private:
    bool read_bytes(std::uint64_t offset, std::span<std::uint8_t> out) {
        if (offset > size_ || out.size() > size_ - offset) {
            return false;
        }
        stream_.seekg(static_cast<std::streamoff>(offset));
        stream_.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
        return static_cast<bool>(stream_);
    }

    std::ifstream stream_;
    std::uint64_t size_;
    bool is_64_bit_;
    bool is_little_endian_;
};

std::optional<std::vector<Segment>> read_segments(ElfFile& elf) {
    const bool wide = elf.is_64_bit();
    const auto table_offset = elf.read_word(wide ? 32 : 28);
    const auto entry_size = elf.read_unsigned(wide ? 54 : 42, 2);
    const auto count = elf.read_unsigned(wide ? 56 : 44, 2);
    if (!table_offset || !entry_size || !count || *count > max_program_headers) {
        return std::nullopt;
    }

    std::vector<Segment> segments;
    for (std::uint64_t index = 0; index < *count; ++index) {
        const std::uint64_t base = *table_offset + (index * *entry_size);
        const auto type = elf.read_unsigned(base, 4);
        const auto offset = elf.read_word(base + (wide ? 8 : 4));
        const auto address = elf.read_word(base + (wide ? 16 : 8));
        const auto file_size = elf.read_word(base + (wide ? 32 : 16));
        if (!type || !offset || !address || !file_size) {
            return std::nullopt;
        }
        segments.push_back(
            {.type = *type, .offset = *offset, .address = *address, .file_size = *file_size});
    }
    return segments;
}

/// Converts a virtual address to a file offset through the PT_LOAD segments.
std::optional<std::uint64_t> file_offset_of(std::span<const Segment> segments,
                                            std::uint64_t address) {
    for (const Segment& segment : segments) {
        if (segment.type == segment_load && address >= segment.address &&
            address - segment.address < segment.file_size) {
            return segment.offset + (address - segment.address);
        }
    }
    return std::nullopt;
}

struct DynamicSection {
    std::optional<std::uint64_t> string_table_address;
    std::optional<std::uint64_t> soname_offset;
    std::vector<std::uint64_t> needed_offsets;
};

std::optional<DynamicSection> read_dynamic_section(ElfFile& elf, const Segment& dynamic) {
    const std::uint64_t entry_size = elf.is_64_bit() ? 16 : 8;
    const std::uint64_t value_offset = elf.is_64_bit() ? 8 : 4;
    DynamicSection section;

    for (std::uint64_t index = 0; index < max_dynamic_entries; ++index) {
        const std::uint64_t entry = dynamic.offset + (index * entry_size);
        if ((index + 1) * entry_size > dynamic.file_size) {
            break;
        }
        const auto tag = elf.read_word(entry);
        const auto value = elf.read_word(entry + value_offset);
        if (!tag || !value) {
            return std::nullopt;
        }
        if (*tag == tag_null) {
            break;
        }
        if (*tag == tag_strtab) {
            section.string_table_address = value;
        } else if (*tag == tag_soname) {
            section.soname_offset = value;
        } else if (*tag == tag_needed) {
            section.needed_offsets.push_back(*value);
        }
    }
    return section;
}

/// Fills soname and needed from the dynamic section. Returns false if the
/// section cannot be read; the caller then reports ElfKind::Other.
bool read_dependencies(ElfFile& elf, std::span<const Segment> segments, ElfInfo& info) {
    const Segment* dynamic = nullptr;
    for (const Segment& segment : segments) {
        if (segment.type == segment_dynamic) {
            dynamic = &segment;
        }
    }
    if (dynamic == nullptr) {
        return true; // statically linked: no dependencies
    }

    const auto section = read_dynamic_section(elf, *dynamic);
    if (!section || !section->string_table_address) {
        return false;
    }
    const auto table = file_offset_of(segments, *section->string_table_address);
    if (!table) {
        return false;
    }

    if (section->soname_offset) {
        info.soname = elf.read_string(*table + *section->soname_offset);
        if (!info.soname) {
            return false;
        }
    }
    for (const std::uint64_t offset : section->needed_offsets) {
        auto name = elf.read_string(*table + offset);
        if (!name) {
            return false;
        }
        info.needed.push_back(std::move(*name));
    }
    return true;
}

ElfKind kind_of(std::uint64_t type, bool has_interpreter, bool has_soname) noexcept {
    if (type == type_executable) {
        return ElfKind::Executable;
    }
    if (type == type_shared) {
        // A position-independent executable is ET_DYN too: it asks for an
        // interpreter and has no SONAME of its own.
        return has_interpreter && !has_soname ? ElfKind::Executable : ElfKind::SharedLibrary;
    }
    return ElfKind::Other;
}

} // namespace

core::Expected<std::optional<ElfInfo>> read_elf_info(const std::filesystem::path& file) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileOpenFailed, {file.string(), std::to_string(errno)}));
    }
    std::array<std::uint8_t, 6> identification{};
    stream.read(reinterpret_cast<char*>(identification.data()), identification.size());
    if (!stream || !std::equal(elf_magic.begin(), elf_magic.end(), identification.begin())) {
        return std::nullopt; // not ELF
    }

    const std::uint8_t elf_class = identification[4];
    const std::uint8_t data = identification[5];
    if ((elf_class != class_32 && elf_class != class_64) ||
        (data != data_little_endian && data != data_big_endian)) {
        return ElfInfo{};
    }

    std::error_code error;
    const std::uint64_t size = std::filesystem::file_size(file, error);
    if (error) {
        return ElfInfo{};
    }
    ElfFile elf(std::move(stream), size, elf_class == class_64, data == data_little_endian);

    const auto type = elf.read_unsigned(16, 2);
    const auto segments = read_segments(elf);
    if (!type || !segments) {
        return ElfInfo{};
    }

    ElfInfo info;
    if (!read_dependencies(elf, *segments, info)) {
        return ElfInfo{};
    }
    const bool has_interpreter = std::ranges::any_of(
        *segments, [](const Segment& segment) { return segment.type == segment_interp; });
    info.kind = kind_of(*type, has_interpreter, info.soname.has_value());
    return info;
}

} // namespace kpb::package
