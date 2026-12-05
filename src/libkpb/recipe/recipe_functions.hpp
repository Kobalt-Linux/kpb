// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace kpb::recipe {

/// Which optional phase functions a KPBUILD defines. package() is always there:
/// a recipe without it is refused.
struct RecipeFunctions {
    bool prepare = false;
    bool build = false;
    bool check = false;
};

} // namespace kpb::recipe
