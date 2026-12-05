// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "temporary_directory.hpp"
#include "test_package.hpp"
#include "transaction/install_options.hpp"
#include "transaction/remove_options.hpp"

namespace kpb::tests {

/// A root to install into and a directory for the package files.
///
/// Integration tests chown files and chroot, so they run as root: in the
/// development container, or inside a user namespace on the host
/// (tests/integration/run-in-namespace.sh). Otherwise each test is skipped.
class TestRoot {
public:
    TestRoot();

    TestRoot(const TestRoot&) = delete;
    TestRoot& operator=(const TestRoot&) = delete;
    TestRoot(TestRoot&&) = delete;
    TestRoot& operator=(TestRoot&&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const noexcept;

    /// Writes a package file and returns its path.
    [[nodiscard]] std::filesystem::path package(const TestPackage& package) const;

    [[nodiscard]] transaction::InstallOptions
    install_options(std::vector<std::filesystem::path> files) const;
    [[nodiscard]] transaction::RemoveOptions remove_options(std::vector<std::string> names) const;

    /// Plans and executes, failing the test on any error or problem.
    void install(std::vector<std::filesystem::path> files) const;
    void remove(std::vector<std::string> names) const;

    /// Skips the test unless files can be given to IDs other than root, which
    /// needs subordinate IDs mapped into the namespace.
    void require_system_ids() const;

    /// Makes /usr/bin/bash work inside the root, for .INSTALL scripts and hooks,
    /// by copying the host's bash with its loader and libraries. Any distribution
    /// works; the test is skipped if ldd cannot list them.
    void provide_bash() const;

    [[nodiscard]] std::string read(const std::string& path) const;
    void write(const std::string& path, std::string_view text) const;
    [[nodiscard]] bool exists(const std::string& path) const;

private:
    TemporaryDirectory root_;
    TemporaryDirectory packages_;
};

/// The parent directories of `path`, as directory entries ("usr", "usr/bin").
[[nodiscard]] std::vector<TestEntry> parents_of(const std::string& path);

} // namespace kpb::tests
