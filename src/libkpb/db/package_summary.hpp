// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>

#include "db/install_reason.hpp"

namespace kpb::db {

/// What a listing of installed packages shows, without the child tables.
struct PackageSummary {
    std::string name;
    std::int64_t epoch = 0;
    std::string pkgver;
    std::int64_t pkgrel = 0;
    std::string description;
    InstallReason reason = InstallReason::Explicit;
    std::string arch;
};

} // namespace kpb::db
