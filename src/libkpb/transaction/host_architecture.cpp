// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/host_architecture.hpp"

#include <sys/utsname.h>

namespace kpb::transaction {

std::string host_architecture() {
    utsname names{};
    if (::uname(&names) != 0) {
        return {};
    }
    return names.machine;
}

bool is_installable_architecture(const std::string& package_arch, const std::string& machine) {
    return package_arch == "any" || package_arch == machine;
}

} // namespace kpb::transaction
