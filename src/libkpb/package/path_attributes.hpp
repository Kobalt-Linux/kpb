// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace kpb::package {

/// One `attrs` entry of a KPBUILD (docs/spec/kpbuild.md, D15), already split into
/// its keys. Keys that were not given stay empty.
struct PathAttributes {
    std::string path;
    std::optional<std::string> owner;
    std::optional<std::string> group;
    std::optional<std::uint32_t> mode;
    std::optional<std::string> caps; ///< cap_from_text(3) notation.
};

} // namespace kpb::package
