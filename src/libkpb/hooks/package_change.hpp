// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

#include "hooks/hook_operation.hpp"

namespace kpb::hooks {

/// What a transaction does to one package, as hook triggers see it.
struct PackageChange {
    HookOperation operation = HookOperation::Install;
    std::string package;
    /// The files and symlinks touched, never directories (D56): the new version's
    /// on Install, the removed package's on Remove, both versions' on Upgrade.
    std::vector<std::string> paths;
};

} // namespace kpb::hooks
