// SPDX-License-Identifier: GPL-3.0-or-later
#include "test_root.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

#include <catch2/catch_test_macros.hpp>
#include <sys/mount.h>
#include <unistd.h>

#include "transaction/install_transaction.hpp"
#include "transaction/remove_transaction.hpp"

namespace kpb::tests {

TestRoot::TestRoot() {
    if (::geteuid() != 0) {
        SKIP("needs root, for example inside unshare -rm");
    }
}

TestRoot::~TestRoot() {
    // Before the directories are deleted, or the store would be walked into.
    if (!nix_mount_.empty()) {
        ::umount2(nix_mount_.c_str(), MNT_DETACH);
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

void TestRoot::provide_bash() {
    std::error_code error;
    const auto bash = std::filesystem::canonical("/run/current-system/sw/bin/bash", error);
    if (error || !bash.string().starts_with("/nix/store/")) {
        SKIP("needs a Nix store to provide bash inside the root");
    }
    const std::filesystem::path nix = root_.path() / "nix";
    std::filesystem::create_directories(nix);
    if (::mount("/nix", nix.c_str(), nullptr, MS_BIND | MS_REC, nullptr) != 0) {
        SKIP("needs a mount namespace (unshare -rm)");
    }
    nix_mount_ = nix;
    // Read-only, so that nothing in the test can touch the store.
    if (::mount(nullptr, nix.c_str(), nullptr, MS_REMOUNT | MS_BIND | MS_RDONLY | MS_REC,
                nullptr) != 0) {
        SKIP("could not make the bind mount read-only");
    }
    std::filesystem::create_directories(root_.path() / "usr" / "bin");
    std::filesystem::create_symlink(bash, root_.path() / "usr" / "bin" / "bash");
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
