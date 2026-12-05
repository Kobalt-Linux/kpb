// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>

namespace kpb::recipe {

/// The `options` array of a KPBUILD (docs/spec/kpbuild.md). Each switch the
/// recipe names is set; the others stay empty and take the build.conf default.
struct OptionOverrides {
    std::optional<bool> strip;
    std::optional<bool> check;
    std::optional<bool> docs;
    std::optional<bool> staticlibs;
    std::optional<bool> autodeps;
};

} // namespace kpb::recipe
