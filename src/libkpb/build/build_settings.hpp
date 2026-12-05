// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "package/package_options.hpp"
#include "package/package_writer.hpp"

namespace kpb::build {

/// The compiler flags given to the phases (docs/spec/kpbuild.md).
struct CompilerFlags {
    std::string cflags;
    std::string cxxflags;
    std::string ldflags;
    std::string makeflags;
};

/// Everything a build takes from build.conf and the system (D128). Reading
/// build.conf is not the build's job: whoever calls it fills this in.
struct BuildSettings {
    std::filesystem::path build_root;          ///< BUILDDIR (D33).
    std::filesystem::path package_destination; ///< PKGDEST (D35).
    std::filesystem::path source_cache;        ///< SRCDEST (D35).
    /// Where kpbuild-dump and kpbuild-run are.
    std::filesystem::path libexec_directory = "/usr/libexec/kpb";
    /// The system whose database and sysusers.d the build checks against (D130).
    std::filesystem::path system_root = "/";
    std::string machine; ///< CARCH, as uname(2) names it.
    /// Who builds when KPB runs as root (D14).
    std::string build_user = "kpb-user";
    CompilerFlags flags;
    std::optional<std::string> packager;
    int compression_level = package::default_compression_level;
    package::PackageOptions default_options; ///< For switches the recipe leaves out.
    bool default_check = true;
};

} // namespace kpb::build
