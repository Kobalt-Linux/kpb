// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string_view>
#include <vector>

#include "accounts/sysusers_entry.hpp"
#include "core/expected.hpp"
#include "core/warning.hpp"

namespace kpb::accounts {

/// The applicable lines of a sysusers.d file and the warnings about the rest.
struct SysusersFile {
    std::vector<SysusersEntry> entries;
    std::vector<core::Warning> warnings;
};

/// A sysusers.d file to read: its name, used only to label errors, and its text.
struct SysusersSource {
    std::string_view file_name;
    std::string_view text;
};

/// Reads a sysusers.d(5) file (docs/spec/pacote.md, D96). Lines of type u, g and m
/// are read; other types are skipped with a warning. Fields are separated by
/// blanks; a field may be quoted with double quotes.
[[nodiscard]] core::Expected<SysusersFile> parse_sysusers(const SysusersSource& source);

} // namespace kpb::accounts
