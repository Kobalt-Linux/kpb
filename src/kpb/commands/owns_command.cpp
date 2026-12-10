// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/owns_command.hpp"

#include <filesystem>
#include <string>
#include <vector>

#include "db/package_store.hpp"
#include "i18n/translation.hpp"
#include "installed_database.hpp"
#include "package_display.hpp"
#include "terminal.hpp"

namespace kpb::cli {

namespace {

ExitStatus failed(const core::Error& error) {
    print_error(error);
    return exit_status_for(error);
}

/// The path as the database keeps it: relative to the root, without a leading
/// "/" or a trailing one. A relative argument is taken from the current
/// directory; symbolic links are not followed.
std::string database_path(const std::string& argument) {
    std::filesystem::path path(argument);
    if (path.is_relative()) {
        std::error_code error;
        path = std::filesystem::current_path(error) / path;
    }
    std::string text = path.lexically_normal().relative_path().string();
    while (text.ends_with('/')) {
        text.pop_back();
    }
    return text;
}

ExitStatus no_owner(const std::string& path) {
    print_error(i18n::fill(i18n::tr("no package owns {0}"), {{path}}));
    return ExitStatus::Failure;
}

} // namespace

ExitStatus run_owns(const Invocation& invocation) {
    const std::string path = "/" + database_path(invocation.arguments.front());
    auto database = open_installed_database(invocation.global.root);
    if (!database) {
        return failed(database.error());
    }
    if (!*database) {
        return no_owner(path);
    }
    db::PackageStore store(**database);
    const auto owners = store.owners_of(path.substr(1));
    if (!owners) {
        return failed(owners.error());
    }
    if (owners->empty()) {
        return no_owner(path);
    }
    for (const std::string& owner : *owners) {
        const auto found = store.find(owner);
        if (!found || !*found) {
            return failed(found ? core::Error(core::ErrorCode::PackageNotFound, {owner})
                                : found.error());
        }
        const db::PackageRecord& record = **found;
        print_result(
            i18n::fill(i18n::tr("{0} is owned by {1} {2}"),
                       {{path, owner, version_text(record.epoch, record.pkgver, record.pkgrel)}}));
    }
    return ExitStatus::Success;
}

} // namespace kpb::cli
