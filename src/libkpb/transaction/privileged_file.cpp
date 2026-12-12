// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/privileged_file.hpp"

#include <algorithm>
#include <map>
#include <string_view>

#include <fcntl.h>
#include <sys/stat.h>

#include "package/package_checks.hpp"

namespace kpb::transaction {

std::vector<PrivilegedFile> privileged_files_of(std::span<const InspectedPackage> packages) {
    std::vector<PrivilegedFile> files;
    for (const InspectedPackage& package : packages) {
        for (const package::ManifestEntry& entry : package.manifest) {
            if (entry.type != package::EntryType::File) {
                continue;
            }
            PrivilegedFile file{.package = package.info.pkgname,
                                .path = entry.path,
                                .setuid_owner = std::nullopt,
                                .setgid_group = std::nullopt,
                                .caps = entry.caps};
            if ((entry.mode & S_ISUID) != 0) {
                file.setuid_owner = entry.owner;
            }
            if ((entry.mode & S_ISGID) != 0) {
                file.setgid_group = entry.group;
            }
            if (file.setuid_owner || file.setgid_group || file.caps) {
                files.push_back(std::move(file));
            }
        }
    }
    return files;
}

namespace {

/// Every declaration of each directory, across the packages of the transaction.
using DirectoryDeclarations = std::multimap<std::string_view, const package::ManifestEntry*>;

DirectoryDeclarations directory_declarations(std::span<const InspectedPackage> packages) {
    DirectoryDeclarations declarations;
    for (const InspectedPackage& package : packages) {
        for (const package::ManifestEntry& entry : package.manifest) {
            if (entry.type == package::EntryType::Directory) {
                declarations.emplace(entry.path, &entry);
            }
        }
    }
    return declarations;
}

/// Whether `directory`, as it is on disk or, if missing, as the transaction
/// will create it, can be changed only by root.
bool is_root_only_directory(const fs::RootDirectory& root, std::string_view directory,
                            const DirectoryDeclarations& declarations) {
    auto opened =
        root.open_below(directory, O_PATH | O_DIRECTORY | O_NOFOLLOW, fs::Resolution::NoSymlinks);
    struct stat status{};
    if (opened && ::fstat(opened->get(), &status) == 0) {
        constexpr mode_t written_by_others = S_IWGRP | S_IWOTH;
        return status.st_uid == 0 && (status.st_mode & written_by_others) == 0;
    }
    // Missing, or a conflict that step 4 reports.
    const auto [first, last] = declarations.equal_range(directory);
    return std::all_of(first, last, [](const auto& declaration) {
        return package::is_root_only(declaration.second->owner, declaration.second->mode);
    });
}

} // namespace

std::vector<core::Error> check_privileged_directories(const fs::RootDirectory& root,
                                                      std::span<const InspectedPackage> packages,
                                                      std::span<const PrivilegedFile> files) {
    const DirectoryDeclarations declarations = directory_declarations(packages);
    std::vector<core::Error> problems;
    for (const PrivilegedFile& file : files) {
        for (std::string_view parent = file.path; parent.contains('/');) {
            parent = parent.substr(0, parent.rfind('/'));
            if (!is_root_only_directory(root, parent, declarations)) {
                problems.emplace_back(core::ErrorCode::PackagePrivilegedFileUnsafe,
                                      std::vector<std::string>{file.path, std::string(parent)});
                break;
            }
        }
    }
    return problems;
}

} // namespace kpb::transaction
