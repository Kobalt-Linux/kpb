// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace kpb::tests {

/// Describes a minimal ELF file: a header, one PT_LOAD covering the whole file,
/// a PT_DYNAMIC and, optionally, a PT_INTERP.
struct ElfSpec {
    bool is_64_bit;
    bool is_little_endian;
    std::uint16_t type; ///< 2 = ET_EXEC, 3 = ET_DYN
    bool has_interpreter;
    std::optional<std::string> soname;
    std::vector<std::string> needed;
};

/// A shared library with the given soname and dependencies (64-bit, little endian).
[[nodiscard]] ElfSpec shared_library(std::string soname, std::vector<std::string> needed);

/// A position-independent executable with the given dependencies.
[[nodiscard]] ElfSpec pie_executable(std::vector<std::string> needed);

/// The bytes of an ELF file built from `spec`.
[[nodiscard]] std::string build_elf(const ElfSpec& spec);

} // namespace kpb::tests
