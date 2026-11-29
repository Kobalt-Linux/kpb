// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

namespace kpb::package {

/// An optdepend entry, written "name: reason" (D81). It carries no version (D55).
struct OptionalDependency {
    std::string name;
    std::string reason;
};

} // namespace kpb::package
