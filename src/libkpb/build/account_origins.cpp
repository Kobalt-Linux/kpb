// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/account_origins.hpp"

#include <fstream>
#include <functional>
#include <iterator>
#include <set>
#include <string>
#include <system_error>

#include "accounts/sysusers_parser.hpp"

namespace kpb::build {

namespace {

constexpr std::string_view root_account = "root";
constexpr std::string_view sysusers_directory = "usr/lib/sysusers.d";

/// The users and groups declared by the sysusers.d files of one root.
struct DeclaredAccounts {
    std::set<std::string, std::less<>> users{std::string(root_account)};
    std::set<std::string, std::less<>> groups{std::string(root_account)};
};

void add_entries(const accounts::SysusersFile& file, DeclaredAccounts& declared) {
    for (const accounts::SysusersEntry& entry : file.entries) {
        if (entry.type == accounts::SysusersType::User) {
            declared.users.insert(entry.name);
            // A u line without a group creates the group of the same name (D96).
            declared.groups.insert(entry.primary_group.value_or(entry.name));
        } else if (entry.type == accounts::SysusersType::Group) {
            declared.groups.insert(entry.name);
        }
    }
}

void add_directory(const std::filesystem::path& root, DeclaredAccounts& declared) {
    std::error_code error;
    for (const auto& entry :
         std::filesystem::directory_iterator(root / sysusers_directory, error)) {
        if (entry.path().extension() != ".conf" || !entry.is_regular_file(error)) {
            continue;
        }
        std::ifstream stream(entry.path());
        const std::string text{std::istreambuf_iterator<char>(stream), {}};
        const std::string name = entry.path().filename().string();
        if (auto file = accounts::parse_sysusers({.file_name = name, .text = text})) {
            add_entries(*file, declared);
        }
    }
}

void warn_if_unknown(std::vector<core::Warning>& warnings, const std::string& path,
                     const std::optional<std::string>& account,
                     const std::set<std::string, std::less<>>& known) {
    if (account && !known.contains(*account)) {
        warnings.emplace_back(core::WarningCode::UnknownAccountOrigin,
                              std::vector<std::string>{path, *account});
    }
}

} // namespace

std::vector<core::Warning>
unknown_account_origins(std::span<const package::PathAttributes> attributes,
                        const AccountSources& sources) {
    DeclaredAccounts declared;
    add_directory(sources.system_root, declared);
    add_directory(sources.package_root, declared);

    std::vector<core::Warning> warnings;
    for (const package::PathAttributes& entry : attributes) {
        warn_if_unknown(warnings, entry.path, entry.owner, declared.users);
        warn_if_unknown(warnings, entry.path, entry.group, declared.groups);
    }
    return warnings;
}

} // namespace kpb::build
