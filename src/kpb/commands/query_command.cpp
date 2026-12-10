// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/query_command.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

#include "db/package_store.hpp"
#include "installed_database.hpp"
#include "package_display.hpp"
#include "terminal.hpp"

namespace kpb::cli {

namespace {

ExitStatus failed(const core::Error& error) {
    print_error(error);
    return exit_status_for(error);
}

/// The packages the filters ask for, ordered by name.
core::Expected<std::vector<db::PackageSummary>> listed(db::PackageStore& store,
                                                       const Invocation& invocation) {
    if (invocation.has("--explicit")) {
        return store.list(db::InstallReason::Explicit);
    }
    if (invocation.has("--deps")) {
        return store.list(db::InstallReason::Dependency);
    }
    auto all = store.list();
    if (!all || !invocation.has("--orphans")) {
        return all;
    }
    auto orphans = store.find_orphans();
    if (!orphans) {
        return std::unexpected(orphans.error());
    }
    std::erase_if(*all, [&](const db::PackageSummary& package) {
        return !std::ranges::binary_search(*orphans, package.name);
    });
    return all;
}

ExitStatus list_packages(db::PackageStore& store, const Invocation& invocation) {
    const auto packages = listed(store, invocation);
    if (!packages) {
        return failed(packages.error());
    }
    for (const db::PackageSummary& package : *packages) {
        print_result(std::format("{} {}", package.name,
                                 version_text(package.epoch, package.pkgver, package.pkgrel)));
    }
    return ExitStatus::Success;
}

ExitStatus show_package(db::PackageStore& store, const std::string& name) {
    const auto found = store.find(name);
    if (!found) {
        return failed(found.error());
    }
    if (!*found) {
        return failed(core::Error(core::ErrorCode::PackageNotFound, {name}));
    }
    print_fields(package_fields(**found));
    return ExitStatus::Success;
}

} // namespace

ExitStatus run_query(const Invocation& invocation) {
    auto database = open_installed_database(invocation.global.root);
    if (!database) {
        return failed(database.error());
    }
    if (!*database) { // nothing installed
        return invocation.arguments.empty() ? ExitStatus::Success
                                            : failed(core::Error(core::ErrorCode::PackageNotFound,
                                                                 {invocation.arguments.front()}));
    }
    db::PackageStore store(**database);
    return invocation.arguments.empty() ? list_packages(store, invocation)
                                        : show_package(store, invocation.arguments.front());
}

} // namespace kpb::cli
