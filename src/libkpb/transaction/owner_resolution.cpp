// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/owner_resolution.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <tuple>

#include "accounts/sysusers_parser.hpp"

namespace kpb::transaction {

namespace {

bool declares_user(std::span<const accounts::SysusersEntry> declared, const std::string& user) {
    return std::ranges::any_of(declared, [&](const accounts::SysusersEntry& entry) {
        return entry.type == accounts::SysusersType::User && entry.name == user;
    });
}

/// A g line declares a group; a u line without a group of its own also creates
/// the group of the same name (D96).
bool declares_group(std::span<const accounts::SysusersEntry> declared, const std::string& group) {
    return std::ranges::any_of(declared, [&](const accounts::SysusersEntry& entry) {
        return entry.name == group &&
               (entry.type == accounts::SysusersType::Group ||
                (entry.type == accounts::SysusersType::User && !entry.primary_group));
    });
}

} // namespace

core::Expected<DeclaredAccounts>
read_declared_accounts(std::span<const InspectedPackage> packages) {
    DeclaredAccounts declared;
    for (const InspectedPackage& package : packages) {
        for (const SysusersConfig& config : package.sysusers) {
            auto parsed = accounts::parse_sysusers({.file_name = config.path, .text = config.text});
            if (!parsed) {
                return std::unexpected(parsed.error());
            }
            std::ranges::move(parsed->entries, std::back_inserter(declared.entries));
            std::ranges::move(parsed->warnings, std::back_inserter(declared.warnings));
        }
    }
    return declared;
}

std::vector<core::Error> check_owners(std::span<const InspectedPackage> packages,
                                      const accounts::AccountFiles& files,
                                      std::span<const accounts::SysusersEntry> declared) {
    std::vector<core::Error> problems;
    std::set<std::tuple<std::string, std::string, bool>> reported;
    for (const InspectedPackage& package : packages) {
        const std::string& name = package.info.pkgname;
        for (const package::ManifestEntry& entry : package.manifest) {
            if (!files.uid_of(entry.owner) && !declares_user(declared, entry.owner) &&
                reported.emplace(name, entry.owner, true).second) {
                problems.emplace_back(core::ErrorCode::UnknownUser,
                                      std::vector<std::string>{name, entry.owner});
            }
            if (!files.gid_of(entry.group) && !declares_group(declared, entry.group) &&
                reported.emplace(name, entry.group, false).second) {
                problems.emplace_back(core::ErrorCode::UnknownGroup,
                                      std::vector<std::string>{name, entry.group});
            }
        }
    }
    return problems;
}

} // namespace kpb::transaction
