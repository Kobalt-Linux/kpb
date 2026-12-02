// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <vector>

#include "package/elf_kind.hpp"

namespace kpb::package {

/// What the dynamic section of an ELF file says (D37).
struct ElfInfo {
    ElfKind kind = ElfKind::Other;
    std::optional<std::string> soname; ///< DT_SONAME
    std::vector<std::string> needed;   ///< DT_NEEDED, in file order.
};

} // namespace kpb::package
