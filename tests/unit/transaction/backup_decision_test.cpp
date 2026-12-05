// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/backup_decision.hpp"

#include <catch2/catch_test_macros.hpp>

using kpb::core::Sha256Digest;
using kpb::transaction::BackupAction;
using kpb::transaction::decide_backup;

namespace {

constexpr Sha256Digest digest(std::uint8_t value) {
    Sha256Digest result{};
    result.fill(value);
    return result;
}

constexpr Sha256Digest old_hash = digest(1);
constexpr Sha256Digest new_hash = digest(2);
constexpr Sha256Digest edited = digest(3);

} // namespace

// The rows of the table in docs/spec/pacote.md, "Arquivos de backup".

TEST_CASE("a new installation writes the file when the path is free", "[transaction]") {
    CHECK(
        decide_backup({.on_disk = std::nullopt, .installed = std::nullopt, .incoming = new_hash}) ==
        BackupAction::Install);
}

TEST_CASE("a file without an owner is kept and the new one becomes .kpbnew (D53)",
          "[transaction]") {
    CHECK(decide_backup({.on_disk = edited, .installed = std::nullopt, .incoming = new_hash}) ==
          BackupAction::WriteNew);
}

TEST_CASE("upgrades follow the backup table", "[transaction]") {
    CHECK(decide_backup({.on_disk = old_hash, .installed = old_hash, .incoming = new_hash}) ==
          BackupAction::Install);
    CHECK(decide_backup({.on_disk = new_hash, .installed = old_hash, .incoming = new_hash}) ==
          BackupAction::Keep);
    CHECK(decide_backup({.on_disk = edited, .installed = old_hash, .incoming = old_hash}) ==
          BackupAction::Keep);
    CHECK(decide_backup({.on_disk = edited, .installed = old_hash, .incoming = new_hash}) ==
          BackupAction::WriteNew);
    CHECK(decide_backup({.on_disk = std::nullopt, .installed = old_hash, .incoming = new_hash}) ==
          BackupAction::Install);
}
