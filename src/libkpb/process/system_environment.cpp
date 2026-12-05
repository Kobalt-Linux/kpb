// SPDX-License-Identifier: GPL-3.0-or-later
#include "process/system_environment.hpp"

namespace kpb::process {

std::vector<std::string> system_environment() {
    return {"PATH=/usr/bin:/usr/sbin"};
}

} // namespace kpb::process
