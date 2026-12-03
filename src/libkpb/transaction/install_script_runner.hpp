// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

#include "core/expected.hpp"

namespace kpb::transaction {

/// One function of a package's .INSTALL to call.
struct InstallScriptCall {
    std::string_view script;                ///< The whole .INSTALL text.
    std::string_view function;              ///< "pre_install", "post_upgrade"...
    std::span<const std::string> arguments; ///< Versions, as in docs/spec/pacote.md.
};

enum class InstallScriptOutcome : std::uint8_t {
    Ran,            ///< Ran and succeeded, or the function is not defined.
    SkippedNoShell, ///< /usr/bin/bash is not in the root (D115).
};

/// Runs a .INSTALL function as root (D115): the script goes into a private
/// temporary directory under <root>/var/lib/kpb, and bash sources it and calls
/// the function if it is defined. It runs like a hook: chroot into the root
/// unless it is "/", a clean environment with PATH=/usr/bin:/usr/sbin and
/// working directory "/". A failing function returns the process error.
[[nodiscard]] core::Expected<InstallScriptOutcome>
run_install_script(const std::filesystem::path& root, const InstallScriptCall& call);

} // namespace kpb::transaction
