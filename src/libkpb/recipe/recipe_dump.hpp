// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace kpb::recipe {

/// One variable as bash holds it: a string or an array.
struct DumpedVariable {
    bool is_array = false;
    std::vector<std::string> values; ///< Exactly one value for a string.
};

/// What kpbuild-dump printed (D119), before any rule of the format is checked.
/// Variables the KPBUILD does not set are absent.
struct RecipeDump {
    std::map<std::string, DumpedVariable, std::less<>> variables;
    std::set<std::string, std::less<>> functions;
};

} // namespace kpb::recipe
