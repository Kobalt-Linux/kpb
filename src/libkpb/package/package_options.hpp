// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace kpb::package {

/// The post-processing switches of a KPBUILD `options` array (docs/spec/kpbuild.md),
/// after build.conf defaults are applied. `check` is not here: it belongs to the build.
struct PackageOptions {
    bool strip = true;      ///< `!strip` turns it off (D89).
    bool docs = true;       ///< `!docs` removes usr/share/doc and usr/share/info.
    bool staticlibs = true; ///< `!staticlibs` removes shadowed .a files (D90).
    bool autodeps = true;   ///< `!autodeps` turns off the so: dependencies (D37).
};

} // namespace kpb::package
