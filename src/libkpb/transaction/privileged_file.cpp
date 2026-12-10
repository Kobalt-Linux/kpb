// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/privileged_file.hpp"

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

} // namespace kpb::transaction
