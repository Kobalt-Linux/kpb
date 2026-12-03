// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "test_archive.hpp"

namespace kpb::tests {

/// A package to write for a test, with sensible defaults.
struct TestPackage {
    std::string name;
    std::string version = "1.0-1";
    std::string arch = "any";
    /// More .KPKGINFO lines, such as "depend = glibc" or "backup = etc/x.conf".
    std::vector<std::string> info_lines;
    /// The payload, in any order: it is sorted as .FILES requires.
    std::vector<TestEntry> payload;
    std::optional<std::string> install_script;
};

/// Writes `package` as "<directory>/<name>-<version>.kpkg.tar.zst" and returns its path.
std::filesystem::path write_test_package(const std::filesystem::path& directory,
                                         const TestPackage& package);

/// A file entry owned by `owner:group`.
TestEntry owned_file_entry(std::string path, std::string content, std::string owner,
                           std::string group, std::uint32_t mode = 0644);

} // namespace kpb::tests
