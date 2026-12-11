// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/privileged_file.hpp"

#include <string_view>

#include <fcntl.h>
#include <sys/stat.h>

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

std::vector<core::Error> check_privileged_directories(const fs::RootDirectory& root,
                                                      std::span<const PrivilegedFile> files) {
    constexpr mode_t written_by_others = S_IWGRP | S_IWOTH;
    std::vector<core::Error> problems;
    for (const PrivilegedFile& file : files) {
        for (std::string_view parent = file.path; parent.contains('/');) {
            parent = parent.substr(0, parent.rfind('/'));
            auto opened = root.open_below(parent, O_PATH | O_DIRECTORY | O_NOFOLLOW,
                                          fs::Resolution::NoSymlinks);
            struct stat status{};
            if (!opened || ::fstat(opened->get(), &status) != 0) {
                continue; // missing, or a conflict that step 4 reports
            }
            if (status.st_uid != 0 || (status.st_mode & written_by_others) != 0) {
                problems.emplace_back(core::ErrorCode::PackagePrivilegedFileUnsafe,
                                      std::vector<std::string>{file.path, std::string(parent)});
                break;
            }
        }
    }
    return problems;
}

} // namespace kpb::transaction
