// SPDX-License-Identifier: GPL-3.0-or-later
#include "verify/package_verification.hpp"

#include <algorithm>
#include <set>

#include "accounts/account_names.hpp"
#include "db/database.hpp"
#include "db/database_paths.hpp"
#include "db/package_store.hpp"
#include "fs/root_directory.hpp"
#include "verify/path_check.hpp"

namespace kpb::verify {

namespace {

using core::WarningCode;

/// Reports, once per package, owners whose name no longer resolves to the ID
/// recorded at installation (D164).
class AccountCheck {
public:
    AccountCheck(const accounts::AccountNames& names, const std::string& package,
                 std::vector<Finding>& findings)
        : names_(names), package_(package), findings_(findings) {}

    void user(const std::string& name, std::uint32_t recorded) {
        check(name, recorded, names_.uid_of(name),
              {.moved = WarningCode::VerifyUserMoved, .missing = WarningCode::VerifyUserMissing},
              users_);
    }

    void group(const std::string& name, std::uint32_t recorded) {
        check(name, recorded, names_.gid_of(name),
              {.moved = WarningCode::VerifyGroupMoved, .missing = WarningCode::VerifyGroupMissing},
              groups_);
    }

private:
    struct Codes {
        WarningCode moved;
        WarningCode missing;
    };

    void check(const std::string& name, std::uint32_t recorded, std::optional<std::uint32_t> now,
               Codes codes, std::set<std::string>& reported) {
        if (now == recorded || reported.contains(name)) {
            return;
        }
        reported.insert(name);
        const core::Warning detail =
            now ? core::Warning(codes.moved, {name, std::to_string(recorded), std::to_string(*now)})
                : core::Warning(codes.missing, {name});
        findings_.push_back(
            {.package = package_, .kind = FindingKind::Divergence, .detail = detail});
    }

    const accounts::AccountNames& names_;
    const std::string& package_;
    std::vector<Finding>& findings_;
    std::set<std::string> users_;
    std::set<std::string> groups_;
};

/// Checks every path of one package, in path order.
std::size_t verify_package(const fs::RootDirectory& root, const db::PackageRecord& package,
                           const accounts::AccountNames& names, std::vector<Finding>& findings) {
    AccountCheck accounts(names, package.name, findings);
    std::size_t files = 0;
    std::size_t directory = 0;
    // Merge files and directories so that findings come out in path order.
    while (files < package.files.size() || directory < package.directories.size()) {
        const bool take_directory =
            files == package.files.size() ||
            (directory < package.directories.size() &&
             package.directories[directory].path < package.files[files].path);
        if (take_directory) {
            const db::DirectoryRecord& record = package.directories[directory++];
            check_directory({.root = root, .package = package.name, .is_backup = false}, record,
                            findings);
            accounts.user(record.owner_name, record.uid);
            accounts.group(record.group_name, record.gid);
        } else {
            const db::FileRecord& record = package.files[files++];
            const bool is_backup =
                std::ranges::contains(package.backups, record.path, &db::BackupRecord::path);
            check_file({.root = root, .package = package.name, .is_backup = is_backup}, record,
                       findings);
            accounts.user(record.owner_name, record.uid);
            accounts.group(record.group_name, record.gid);
        }
    }
    return package.files.size() + package.directories.size();
}

/// The names to check: those asked for, or every installed package.
core::Expected<std::vector<std::string>> names_to_check(db::PackageStore& store,
                                                        const VerifyRequest& request) {
    if (!request.names.empty()) {
        std::vector<std::string> names = request.names;
        std::ranges::sort(names);
        names.erase(std::ranges::unique(names).begin(), names.end());
        return names;
    }
    auto installed = store.list();
    if (!installed) {
        return std::unexpected(installed.error());
    }
    std::vector<std::string> names;
    names.reserve(installed->size());
    for (const db::PackageSummary& package : *installed) {
        names.push_back(package.name);
    }
    return names;
}

} // namespace

core::Expected<VerifyReport> verify_packages(const VerifyRequest& request) {
    auto database = db::Database::open_read_only_in(request.root);
    if (!database) {
        if (database.error().code() == core::ErrorCode::DatabaseNotFound) {
            if (request.names.empty()) {
                return VerifyReport{};
            }
            return std::unexpected(
                core::Error(core::ErrorCode::PackageNotFound, {request.names.front()}));
        }
        return std::unexpected(database.error());
    }
    const auto root = fs::RootDirectory::open(request.root);
    if (!root) {
        return std::unexpected(root.error());
    }
    const auto names = accounts::AccountNames::load(*root);
    if (!names) {
        return std::unexpected(names.error());
    }
    db::PackageStore store(*database);
    const auto wanted = names_to_check(store, request);
    if (!wanted) {
        return std::unexpected(wanted.error());
    }

    VerifyReport report;
    for (const std::string& name : *wanted) {
        auto package = store.find(name);
        if (!package) {
            return std::unexpected(package.error());
        }
        if (!*package) {
            return std::unexpected(core::Error(core::ErrorCode::PackageNotFound, {name}));
        }
        report.paths += verify_package(*root, **package, *names, report.findings);
        ++report.packages;
    }
    return report;
}

} // namespace kpb::verify
