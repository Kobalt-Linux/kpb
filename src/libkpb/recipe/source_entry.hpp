// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>

#include "core/sha256_digest.hpp"

namespace kpb::recipe {

/// One item of `source`, with its sha256sums entry (docs/spec/kpbuild.md, D123).
struct SourceEntry {
    /// The file name the source gets in SRCDEST and $srcdir.
    std::string name;
    /// Where to download it from. Without it, the source is the recipe file `name`.
    std::optional<std::string> url;
    core::Sha256Digest sha256{};
    /// False for sources listed in `noextract`.
    bool extract = true;
};

} // namespace kpb::recipe
