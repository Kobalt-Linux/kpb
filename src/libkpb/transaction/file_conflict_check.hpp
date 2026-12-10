// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <span>
#include <vector>

#include "core/error.hpp"
#include "core/expected.hpp"
#include "db/package_store.hpp"
#include "transaction/inspected_package.hpp"

namespace kpb::transaction {

/// Whether temporary files of the last transaction may still be on disk.
enum class LeftoverFiles : bool { NotExpected, Expected };

/// The file conflicts of step 4 (docs/spec/pacote.md, "Conflitos com o disco"),
/// returned as problems:
///
/// - a file or symlink owned by another package (FileOwnedByPackage), unless that
///   package is upgraded in this transaction and its new version drops the path (D109);
/// - one that exists on disk without an owner (FileExistsOnDisk), except a
///   backup path that is a regular file (D52, D113);
/// - the same file or symlink in two packages of the transaction (FileInTwoPackages);
/// - a type on disk that cannot be replaced: a directory where the package has a
///   file or symlink, anything but a directory where it has a directory (a
///   symlink included, D110), or a backup path that is not a regular file (D113)
///   (FileTypeMismatch);
/// - a <path>.kpb-tmp on disk (FileExistsOnDisk), unless the last transaction
///   failed and left it there (D192).
[[nodiscard]] core::Expected<std::vector<core::Error>>
check_file_conflicts(const std::filesystem::path& root, db::PackageStore& store,
                     std::span<const InspectedPackage> arriving, LeftoverFiles leftovers);

} // namespace kpb::transaction
