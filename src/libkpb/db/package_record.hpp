// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "db/backup_record.hpp"
#include "db/directory_record.hpp"
#include "db/file_record.hpp"
#include "db/install_reason.hpp"
#include "db/relation_record.hpp"

namespace kpb::db {

/// An installed package with everything the database keeps about it: the row of
/// the packages table and the rows of its child tables (docs/spec/banco-local.md).
struct PackageRecord {
    std::string name;
    std::int64_t epoch = 0;
    std::string pkgver;
    std::int64_t pkgrel = 0;
    std::string description;
    std::optional<std::string> url;
    std::string arch;
    std::int64_t installed_size = 0;
    std::int64_t build_date = 0;   ///< Unix time.
    std::int64_t install_date = 0; ///< Unix time.
    std::optional<std::string> packager;
    InstallReason reason = InstallReason::Explicit;
    std::string origin;                        ///< "local" or "repo:<name>" (D43).
    std::optional<std::string> install_script; ///< Contents of the .INSTALL file.

    std::vector<std::string> licenses;
    std::vector<RelationRecord> relations;
    std::vector<FileRecord> files;
    std::vector<DirectoryRecord> directories;
    std::vector<BackupRecord> backups;
};

} // namespace kpb::db
