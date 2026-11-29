// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

#include "core/sha256_digest.hpp"

namespace kpb::db {

/// One row of the backups table: a preserved configuration file and the hash of
/// the file that came in the package, even when it was written as .kpbnew (D54).
struct BackupRecord {
    std::string path;
    core::Sha256Digest sha256{};
};

} // namespace kpb::db
