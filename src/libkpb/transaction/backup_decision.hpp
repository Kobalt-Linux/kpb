// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>

#include "core/sha256_digest.hpp"

namespace kpb::transaction {

/// What to do with a backup path (docs/spec/pacote.md, "Arquivos de backup").
enum class BackupAction : std::uint8_t {
    Install,  ///< Write the new file over the path.
    Keep,     ///< Leave the file on disk as it is and write nothing.
    WriteNew, ///< Leave the file on disk and write the new one as <path>.kpbnew.
};

/// The hashes a backup decision compares.
struct BackupState {
    /// The file on disk, absent if there is none.
    std::optional<core::Sha256Digest> on_disk;
    /// What the installed version had (D113), absent if the path is new to the package.
    std::optional<core::Sha256Digest> installed;
    core::Sha256Digest incoming{};
};

/// The table of docs/spec/pacote.md (D53, D113).
[[nodiscard]] BackupAction decide_backup(const BackupState& state);

} // namespace kpb::transaction
