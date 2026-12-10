// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/files_command.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "db/package_store.hpp"
#include "installed_database.hpp"
#include "terminal.hpp"

namespace kpb::cli {

namespace {

ExitStatus failed(const core::Error& error) {
    print_error(error);
    return exit_status_for(error);
}

/// Every path of the package, directories included, in order.
std::vector<std::string> paths_of(const db::PackageRecord& record) {
    std::vector<std::string> paths;
    paths.reserve(record.directories.size() + record.files.size());
    for (const db::DirectoryRecord& directory : record.directories) {
        paths.push_back("/" + directory.path);
    }
    for (const db::FileRecord& file : record.files) {
        paths.push_back("/" + file.path);
    }
    std::ranges::sort(paths);
    return paths;
}

} // namespace

ExitStatus run_files(const Invocation& invocation) {
    const std::string& name = invocation.arguments.front();
    auto database = open_installed_database(invocation.global.root);
    if (!database) {
        return failed(database.error());
    }
    if (!*database) {
        return failed(core::Error(core::ErrorCode::PackageNotFound, {name}));
    }
    db::PackageStore store(**database);
    const auto found = store.find(name);
    if (!found) {
        return failed(found.error());
    }
    if (!*found) {
        return failed(core::Error(core::ErrorCode::PackageNotFound, {name}));
    }
    for (const std::string& path : paths_of(**found)) {
        print_result(path);
    }
    return ExitStatus::Success;
}

} // namespace kpb::cli
