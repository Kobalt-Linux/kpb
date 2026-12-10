// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/file_conflict_check.hpp"

#include <algorithm>
#include <map>
#include <string>

#include <sys/stat.h>

#include "transaction/staged_changes.hpp"

namespace kpb::transaction {

namespace {

enum class DiskType : std::uint8_t { Missing, Directory, RegularFile, Other };

DiskType disk_type_of(const std::filesystem::path& path) {
    struct stat status{};
    if (::lstat(path.c_str(), &status) != 0) {
        return DiskType::Missing;
    }
    if (S_ISDIR(status.st_mode)) {
        return DiskType::Directory;
    }
    return S_ISREG(status.st_mode) ? DiskType::RegularFile : DiskType::Other;
}

bool is_backup(const InspectedPackage& package, const std::string& path) {
    return std::ranges::find(package.info.backups, path) != package.info.backups.end();
}

/// Who brings each file or symlink in this transaction.
class ArrivingPaths {
public:
    explicit ArrivingPaths(std::span<const InspectedPackage> arriving) {
        for (const InspectedPackage& package : arriving) {
            names_.push_back(package.info.pkgname);
            for (const package::ManifestEntry& entry : package.manifest) {
                if (entry.type != package::EntryType::Directory) {
                    owners_.emplace(entry.path, package.info.pkgname);
                }
            }
        }
    }

    [[nodiscard]] bool is_arriving_package(const std::string& name) const {
        return std::ranges::find(names_, name) != names_.end();
    }

    /// Packages of the transaction, other than `package`, with this entry's path.
    [[nodiscard]] std::vector<std::string> others_with(const package::ManifestEntry& entry,
                                                       std::string_view package) const {
        std::vector<std::string> others;
        const auto [first, last] = owners_.equal_range(entry.path);
        for (auto it = first; it != last; ++it) {
            if (it->second != package) {
                others.push_back(it->second);
            }
        }
        return others;
    }

private:
    std::vector<std::string> names_;
    std::multimap<std::string, std::string> owners_;
};

class ConflictChecker {
public:
    ConflictChecker(const std::filesystem::path& root, db::PackageStore& store,
                    std::span<const InspectedPackage> arriving, LeftoverFiles leftovers)
        : root_(root), store_(store), packages_(arriving), paths_(arriving), leftovers_(leftovers) {
    }

    core::Expected<std::vector<core::Error>> run() {
        for (const InspectedPackage& package : packages_) {
            for (const package::ManifestEntry& entry : package.manifest) {
                auto checked = entry.type == package::EntryType::Directory
                                   ? check_directory(package, entry)
                                   : check_file(package, entry);
                if (!checked) {
                    return std::unexpected(checked.error());
                }
            }
        }
        return std::move(problems_);
    }

private:
    core::Expected<void> check_directory(const InspectedPackage& package,
                                         const package::ManifestEntry& entry) {
        const DiskType type = disk_type_of(root_ / entry.path);
        if (type != DiskType::Missing && type != DiskType::Directory) {
            add(core::ErrorCode::FileTypeMismatch, {entry.path, package.info.pkgname});
        }
        return {};
    }

    core::Expected<void> check_file(const InspectedPackage& package,
                                    const package::ManifestEntry& entry) {
        const std::string& name = package.info.pkgname;
        for (const std::string& other : paths_.others_with(entry, name)) {
            if (name < other) { // report each pair once
                add(core::ErrorCode::FileInTwoPackages, {entry.path, name, other});
            }
        }

        check_temporary(entry, name);
        const DiskType type = disk_type_of(root_ / entry.path);
        if (type == DiskType::Missing) {
            return {};
        }
        const bool backup = is_backup(package, entry.path);
        if (type == DiskType::Directory || (backup && type != DiskType::RegularFile)) {
            add(core::ErrorCode::FileTypeMismatch, {entry.path, name});
            return {};
        }

        auto owners = store_.owners_of(entry.path);
        if (!owners) {
            return std::unexpected(owners.error());
        }
        if (owners->empty()) {
            if (!backup) {
                add(core::ErrorCode::FileExistsOnDisk, {entry.path, name});
            }
            return {};
        }
        for (const std::string& owner : *owners) {
            // An arriving owner either drops the path (D109) or was reported above.
            if (owner != name && !paths_.is_arriving_package(owner)) {
                add(core::ErrorCode::FileOwnedByPackage, {entry.path, name, owner});
            }
        }
        return {};
    }

    /// The extraction writes <path>.kpb-tmp, deleting what is there first: only a
    /// file the last, failed, transaction left may be deleted (D192).
    void check_temporary(const package::ManifestEntry& entry, const std::string& package) {
        const std::string temporary = temporary_name_of(entry.path);
        const DiskType type = disk_type_of(root_ / temporary);
        if (type == DiskType::Missing) {
            return;
        }
        if (type == DiskType::Directory || leftovers_ == LeftoverFiles::NotExpected) {
            add(core::ErrorCode::FileExistsOnDisk, {temporary, package});
        }
    }

    void add(core::ErrorCode code, std::vector<std::string> params) {
        problems_.emplace_back(code, std::move(params));
    }

    const std::filesystem::path& root_;
    db::PackageStore& store_;
    std::span<const InspectedPackage> packages_;
    ArrivingPaths paths_;
    LeftoverFiles leftovers_;
    std::vector<core::Error> problems_;
};

} // namespace

core::Expected<std::vector<core::Error>>
check_file_conflicts(const std::filesystem::path& root, db::PackageStore& store,
                     std::span<const InspectedPackage> arriving, LeftoverFiles leftovers) {
    return ConflictChecker(root, store, arriving, leftovers).run();
}

} // namespace kpb::transaction
