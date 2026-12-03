// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>

#include "core/expected.hpp"
#include "hooks/hook.hpp"

namespace kpb::hooks {

/// A .hook file to read: its file name, which becomes the hook's name, and its text.
struct HookSource {
    std::string_view file_name;
    std::string_view text;
};

/// Reads a .hook file and checks every rule of docs/spec/hooks.md (D100, D101).
[[nodiscard]] core::Expected<Hook> parse_hook(const HookSource& source);

} // namespace kpb::hooks
