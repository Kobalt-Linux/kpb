// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/info_command.hpp"

#include "package/package_file.hpp"
#include "package_display.hpp"
#include "terminal.hpp"

namespace kpb::cli {

ExitStatus run_info(const Invocation& invocation) {
    const auto file = package::PackageFile::open(invocation.arguments.front());
    if (!file) {
        print_error(file.error());
        return exit_status_for(file.error());
    }
    print_fields(package_fields(file->info()));
    return ExitStatus::Success;
}

} // namespace kpb::cli
