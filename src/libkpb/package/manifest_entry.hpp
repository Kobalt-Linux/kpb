// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "core/sha256_digest.hpp"
#include "package/entry_type.hpp"

namespace kpb::package {

/// One line of .FILES (docs/spec/pacote.md, D53, D82).
///
/// Owners are names, never numbers (D15). Directories and symlinks have size 0;
/// symlinks have mode 0777. Only files carry a hash and capabilities.
struct ManifestEntry {
    EntryType type = EntryType::File;
    std::uint32_t mode = 0;
    std::string owner;
    std::string group;
    std::uint64_t size = 0;
    std::optional<core::Sha256Digest> sha256; ///< Files only.
    std::optional<std::string> link_target;   ///< Symlinks only.
    std::optional<std::string> caps;          ///< Files only; cap_from_text(3) notation.
    std::string path;                         ///< Package path, without a leading '/'.
};

} // namespace kpb::package
