// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>

#include "core/expected.hpp"
#include "package/package_file.hpp"
#include "transaction/inspected_package.hpp"

namespace kpb::transaction {

/// Reads a package file completely (step 2): the metadata, the architecture
/// against `machine` (D104), the SHA-256 of every file, and the contents of its
/// sysusers.d files (D105). Nothing is written anywhere.
[[nodiscard]] core::Expected<InspectedPackage> inspect_package(const std::filesystem::path& file,
                                                               const std::string& machine);

/// Opens the package again for extraction (step 9). Its .KPKGINFO, .FILES and
/// .INSTALL must be exactly the ones inspected, or the file was replaced in
/// between (PackageChangedOnDisk, D105).
[[nodiscard]] core::Expected<package::PackageFile> reopen_package(const InspectedPackage& package);

/// Whether a package path is a sysusers.d file: usr/lib/sysusers.d/<name>.conf.
[[nodiscard]] bool is_sysusers_path(std::string_view path);

} // namespace kpb::transaction
