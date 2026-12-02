// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>

#include "core/expected.hpp"
#include "package/elf_info.hpp"

namespace kpb::package {

/// Reads the ELF header, the program headers and the dynamic section of a file,
/// with KPB's own parser (D40). Handles 32 and 64 bits, little and big endian.
///
/// Returns nothing for a file that is not ELF. An ELF file too malformed to read
/// is reported as ElfKind::Other without dependencies rather than as an error, so
/// that data files that happen to start with the ELF magic never break a build.
[[nodiscard]] core::Expected<std::optional<ElfInfo>>
read_elf_info(const std::filesystem::path& file);

} // namespace kpb::package
