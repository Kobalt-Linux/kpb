// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::package {

/// What an ELF file is, as far as stripping and library dependencies care.
enum class ElfKind : std::uint8_t {
    Executable,    ///< ET_EXEC, or a position-independent executable.
    SharedLibrary, ///< ET_DYN that is not an executable.
    Other,         ///< Object files, core dumps, or ELF too malformed to read.
};

} // namespace kpb::package
