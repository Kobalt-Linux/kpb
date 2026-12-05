// SPDX-License-Identifier: GPL-3.0-or-later
#include "test_root.hpp"

#include <array>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>

#include <catch2/catch_test_macros.hpp>
#include <unistd.h>

#include "transaction/install_transaction.hpp"
#include "transaction/remove_transaction.hpp"

namespace kpb::tests {

namespace {

constexpr std::string_view bash_program = "/usr/bin/bash";

/// A dynamic program and what it needs to start, as ldd(1) lists them: the
/// program itself, its loader and its libraries, each by absolute path.
std::vector<std::filesystem::path> runtime_files_of(const std::filesystem::path& program) {
    const std::string command = "ldd " + program.string();
    // A fixed command line, in tests only: nothing outside can reach the shell.
    // NOLINTNEXTLINE(bugprone-command-processor)
    const std::unique_ptr<FILE, int (*)(FILE*)> output(::popen(command.c_str(), "r"), ::pclose);
    if (!output) {
        return {};
    }
    std::vector<std::filesystem::path> files = {program};
    std::array<char, 4096> line{};
    while (std::fgets(line.data(), static_cast<int>(line.size()), output.get()) != nullptr) {
        std::istringstream words(line.data());
        std::string word;
        while (words >> word) {
            // "libc.so.6 => /usr/lib/libc.so.6 (0x...)" and the loader line
            // "/lib64/ld-linux-x86-64.so.2 (0x...)": every absolute path is needed.
            if (word.starts_with('/')) {
                files.emplace_back(word);
            }
        }
    }
    return files;
}

} // namespace

TestRoot::TestRoot() {
    if (::geteuid() != 0) {
        SKIP("needs root: run through tests/integration/run-in-namespace.sh or the container");
    }
}

const std::filesystem::path& TestRoot::path() const noexcept {
    return root_.path();
}

std::filesystem::path TestRoot::package(const TestPackage& package) const {
    return write_test_package(packages_.path(), package);
}

transaction::InstallOptions
TestRoot::install_options(std::vector<std::filesystem::path> files) const {
    transaction::InstallOptions options;
    options.root = root_.path();
    options.files = std::move(files);
    options.command = "kpb install";
    options.machine = "x86_64";
    options.hook_owner = ::geteuid();
    return options;
}

transaction::RemoveOptions TestRoot::remove_options(std::vector<std::string> names) const {
    transaction::RemoveOptions options;
    options.root = root_.path();
    options.names = std::move(names);
    options.command = "kpb remove";
    options.hook_owner = ::geteuid();
    return options;
}

void TestRoot::install(std::vector<std::filesystem::path> files) const {
    auto planned = transaction::InstallTransaction::plan(install_options(std::move(files)));
    REQUIRE(planned);
    REQUIRE(planned->problems().empty());
    REQUIRE(planned->execute());
}

void TestRoot::remove(std::vector<std::string> names) const {
    auto planned = transaction::RemoveTransaction::plan(remove_options(std::move(names)));
    REQUIRE(planned);
    REQUIRE(planned->problems().empty());
    REQUIRE(planned->execute());
}

void TestRoot::require_system_ids() const {
    const std::filesystem::path probe = root_.path() / "id-probe";
    std::ofstream(probe) << "";
    const bool mapped = ::chown(probe.c_str(), 999, 999) == 0;
    std::filesystem::remove(probe);
    if (!mapped) {
        SKIP("needs subordinate IDs mapped into the namespace");
    }
}

void TestRoot::provide_bash() const {
    const auto files = runtime_files_of(bash_program);
    if (files.empty()) {
        SKIP("could not list what /usr/bin/bash needs with ldd");
    }
    for (const std::filesystem::path& file : files) {
        const std::filesystem::path copy = root_.path() / file.relative_path();
        std::filesystem::create_directories(copy.parent_path());
        // copy_file follows symlinks, so the copy has the contents under the name
        // the program or the loader asks for.
        std::filesystem::copy_file(file, copy, std::filesystem::copy_options::skip_existing);
    }
}

std::string TestRoot::read(const std::string& path) const {
    std::ifstream stream(root_.path() / path);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

void TestRoot::write(const std::string& path, std::string_view text) const {
    const std::filesystem::path file = root_.path() / path;
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file) << text;
}

bool TestRoot::exists(const std::string& path) const {
    std::error_code error;
    return std::filesystem::exists(std::filesystem::symlink_status(root_.path() / path, error));
}

std::vector<TestEntry> parents_of(const std::string& path) {
    std::vector<TestEntry> parents;
    for (std::size_t slash = path.find('/'); slash != std::string::npos;
         slash = path.find('/', slash + 1)) {
        parents.push_back(directory_entry(path.substr(0, slash)));
    }
    return parents;
}

} // namespace kpb::tests
