// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::core {

/// Identifies a warning. Like ErrorCode, it carries no text: the frontend
/// translates it (D58, D59, D91).
enum class WarningCode : std::uint8_t {
    // package module: post-processing
    HardlinkConverted,          ///< D24. Params: path, the path it now points to.
    ExtendedAttributeDiscarded, ///< D26. Params: path, attribute name.
    BuildDirectoryReference,    ///< A file embeds the <builddir> path. Params: path.
    FixedPathLibrary,           ///< A NEEDED with "/", left out of so: (D92). Params: path, needed.

    // hooks module (D56)
    HookUntrusted,         ///< Not owned by root, or writable by others. Params: path.
    HookInvalidIgnored,    ///< Invalid hook that arrived in this transaction. Params: hook file.
    HookExecutableMissing, ///< Params: hook file, executable.
    HookFailed,            ///< A hook failed without stopping the transaction. Params: hook file.

    // accounts module
    SysusersUnsupportedLine, ///< A line type outside u, g and m (D96). Params: file, line, type.
};

} // namespace kpb::core
