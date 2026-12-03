// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/package_record_builder.hpp"

#include <algorithm>
#include <string>

#include "transaction/relation_conversion.hpp"

namespace kpb::transaction {

namespace {

constexpr std::string_view local_origin = "local";

struct Ids {
    std::uint32_t uid;
    std::uint32_t gid;
};

core::Expected<Ids> ids_of(const InspectedPackage& package, const package::ManifestEntry& entry,
                           const accounts::AccountFiles& accounts) {
    const auto uid = accounts.uid_of(entry.owner);
    if (!uid) {
        return std::unexpected(
            core::Error(core::ErrorCode::UnknownUser, {package.info.pkgname, entry.owner}));
    }
    const auto gid = accounts.gid_of(entry.group);
    if (!gid) {
        return std::unexpected(
            core::Error(core::ErrorCode::UnknownGroup, {package.info.pkgname, entry.group}));
    }
    return Ids{.uid = *uid, .gid = *gid};
}

db::FileRecord file_record(const package::ManifestEntry& entry, const Ids& ids) {
    return {.path = entry.path,
            .type = entry.type == package::EntryType::Symlink ? db::FileType::Symlink
                                                              : db::FileType::File,
            .mode = entry.mode,
            .owner_name = entry.owner,
            .group_name = entry.group,
            .uid = ids.uid,
            .gid = ids.gid,
            .caps = entry.caps,
            .size = entry.size,
            .sha256 = entry.sha256,
            .link_target = entry.link_target};
}

db::DirectoryRecord directory_record(const package::ManifestEntry& entry, const Ids& ids) {
    return {.path = entry.path,
            .mode = entry.mode,
            .owner_name = entry.owner,
            .group_name = entry.group,
            .uid = ids.uid,
            .gid = ids.gid};
}

db::PackageRecord package_row(const package::PackageInfo& info, const RecordDetails& details) {
    db::PackageRecord record;
    record.name = info.pkgname;
    record.epoch = static_cast<std::int64_t>(info.version.epoch());
    record.pkgver = info.version.pkgver();
    record.pkgrel = static_cast<std::int64_t>(info.version.pkgrel().value_or(0));
    record.description = info.pkgdesc;
    record.url = info.url;
    record.arch = info.arch;
    record.installed_size = static_cast<std::int64_t>(info.size);
    record.build_date = info.builddate;
    record.install_date = details.install_date;
    record.packager = info.packager;
    record.reason = details.reason;
    record.origin = std::string(local_origin);
    record.licenses = info.licenses;
    record.relations = relations_of(info);
    return record;
}

} // namespace

core::Expected<db::PackageRecord> build_package_record(const InspectedPackage& package,
                                                       const accounts::AccountFiles& accounts,
                                                       const RecordDetails& details) {
    db::PackageRecord record = package_row(package.info, details);
    record.install_script = package.install_script;

    for (const package::ManifestEntry& entry : package.manifest) {
        const auto ids = ids_of(package, entry, accounts);
        if (!ids) {
            return std::unexpected(ids.error());
        }
        if (entry.type == package::EntryType::Directory) {
            record.directories.push_back(directory_record(entry, *ids));
        } else {
            record.files.push_back(file_record(entry, *ids));
        }
        const bool is_backup = std::ranges::contains(package.info.backups, entry.path);
        if (is_backup && entry.sha256) {
            record.backups.push_back({.path = entry.path, .sha256 = *entry.sha256});
        }
    }
    return record;
}

} // namespace kpb::transaction
