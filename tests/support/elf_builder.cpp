// SPDX-License-Identifier: GPL-3.0-or-later
#include "elf_builder.hpp"

#include <utility>

namespace kpb::tests {

namespace {

constexpr std::string_view interpreter = "/lib/ld-linux.so.2";

/// Appends integers in the byte order and word size of the ELF being built.
class ElfBytes {
public:
    ElfBytes(bool is_64_bit, bool is_little_endian)
        : is_64_bit_(is_64_bit), is_little_endian_(is_little_endian) {}

    /// Appends `value` as an integer of `Width` bytes.
    template <std::size_t Width>
    void put(std::uint64_t value) {
        for (std::size_t index = 0; index < Width; ++index) {
            const std::size_t shift = 8 * (is_little_endian_ ? index : Width - 1 - index);
            bytes_ += static_cast<char>((value >> shift) & 0xFFU);
        }
    }
    void put_word(std::uint64_t value) {
        if (is_64_bit_) {
            put<8>(value);
        } else {
            put<4>(value);
        }
    }
    void put_text(std::string_view text) { bytes_ += text; }

    [[nodiscard]] std::string take() { return std::move(bytes_); }

private:
    bool is_64_bit_;
    bool is_little_endian_;
    std::string bytes_;
};

/// One program header: where a segment is in the file, which is also its address.
struct SegmentFields {
    std::uint32_t type;
    std::uint64_t offset;
    std::uint64_t size;
};

void put_segment(ElfBytes& out, bool is_64_bit, const SegmentFields& segment) {
    const auto [type, offset, size] = segment;
    if (is_64_bit) {
        out.put<4>(type);
        out.put<4>(4); // flags
        out.put_word(offset);
        out.put_word(offset); // vaddr: the file is mapped at address 0
        out.put_word(offset); // paddr
        out.put_word(size);
        out.put_word(size);
        out.put_word(1); // align
    } else {
        out.put<4>(type);
        out.put_word(offset);
        out.put_word(offset);
        out.put_word(offset);
        out.put_word(size);
        out.put_word(size);
        out.put<4>(4);
        out.put_word(1);
    }
}

} // namespace

ElfSpec shared_library(std::string soname, std::vector<std::string> needed) {
    return ElfSpec{.is_64_bit = true,
                   .is_little_endian = true,
                   .type = 3,
                   .has_interpreter = false,
                   .soname = std::move(soname),
                   .needed = std::move(needed)};
}

ElfSpec pie_executable(std::vector<std::string> needed) {
    return ElfSpec{.is_64_bit = true,
                   .is_little_endian = true,
                   .type = 3,
                   .has_interpreter = true,
                   .soname = std::nullopt,
                   .needed = std::move(needed)};
}

std::string build_elf(const ElfSpec& spec) {
    const std::uint64_t header_size = spec.is_64_bit ? 64 : 52;
    const std::uint64_t segment_size = spec.is_64_bit ? 56 : 32;
    const std::uint64_t dynamic_entry_size = spec.is_64_bit ? 16 : 8;
    const std::uint64_t segment_count = spec.has_interpreter ? 3 : 2;

    // String table: a leading NUL, then each name followed by a NUL.
    std::string strings(1, '\0');
    std::vector<std::uint64_t> needed_offsets;
    for (const std::string& name : spec.needed) {
        needed_offsets.push_back(strings.size());
        strings += name + '\0';
    }
    std::optional<std::uint64_t> soname_offset;
    if (spec.soname) {
        soname_offset = strings.size();
        strings += *spec.soname + '\0';
    }

    const std::uint64_t dynamic_count =
        needed_offsets.size() + (soname_offset ? 1 : 0) + 2 /* STRTAB, NULL */;
    const std::uint64_t interp_offset = header_size + (segment_count * segment_size);
    const std::uint64_t interp_size = spec.has_interpreter ? interpreter.size() + 1 : 0;
    const std::uint64_t strings_offset = interp_offset + interp_size;
    const std::uint64_t dynamic_offset = strings_offset + strings.size();
    const std::uint64_t dynamic_size = dynamic_count * dynamic_entry_size;
    const std::uint64_t total_size = dynamic_offset + dynamic_size;

    ElfBytes out(spec.is_64_bit, spec.is_little_endian);
    out.put_text("\x7F"
                 "ELF");
    out.put<1>(spec.is_64_bit ? 2 : 1);
    out.put<1>(spec.is_little_endian ? 1 : 2);
    out.put<1>(1); // version
    out.put_text(std::string(9, '\0'));
    out.put<2>(spec.type);
    out.put<2>(62);            // machine
    out.put<4>(1);             // version
    out.put_word(0);           // entry
    out.put_word(header_size); // program header offset
    out.put_word(0);           // section header offset
    out.put<4>(0);             // flags
    out.put<2>(header_size);
    out.put<2>(segment_size);
    out.put<2>(segment_count);
    out.put<2>(0);
    out.put<2>(0);
    out.put<2>(0);

    put_segment(out, spec.is_64_bit, {.type = 1, .offset = 0, .size = total_size}); // PT_LOAD
    put_segment(out, spec.is_64_bit,
                {.type = 2, .offset = dynamic_offset, .size = dynamic_size}); // PT_DYNAMIC
    if (spec.has_interpreter) {
        put_segment(out, spec.is_64_bit,
                    {.type = 3, .offset = interp_offset, .size = interp_size}); // PT_INTERP
        out.put_text(interpreter);
        out.put<1>(0);
    }
    out.put_text(strings);

    for (const std::uint64_t offset : needed_offsets) {
        out.put_word(1); // DT_NEEDED
        out.put_word(offset);
    }
    if (soname_offset) {
        out.put_word(14); // DT_SONAME
        out.put_word(*soname_offset);
    }
    out.put_word(5); // DT_STRTAB
    out.put_word(strings_offset);
    out.put_word(0); // DT_NULL
    out.put_word(0);
    return out.take();
}

} // namespace kpb::tests
