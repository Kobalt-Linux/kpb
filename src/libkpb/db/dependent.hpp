// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

#include "db/relation_record.hpp"

namespace kpb::db {

/// An installed package that depends on a given name, with the dependency as
/// it was declared, so the caller can check its version requirement.
struct Dependent {
    std::string package_name;
    RelationRecord dependency;
};

} // namespace kpb::db
