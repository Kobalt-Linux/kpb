// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_root_scanner.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>

#include "core/hex.hpp"
#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::package::EntryType;
using kpb::package::installed_size;
using kpb::package::scan_package_root;

namespace {

void write_file(const std::filesystem::path& file, const std::string& contents,
                std::filesystem::perms mode = std::filesystem::perms::owner_read |
                                              std::filesystem::perms::owner_write |
                                              std::filesystem::perms::group_read |
                                              std::filesystem::perms::others_read) {
    std::ofstream(file, std::ios::binary) << contents;
    std::filesystem::permissions(file, mode);
}

} // namespace

TEST_CASE("a package root becomes a manifest in byte order", "[package]") {
    const kpb::tests::TemporaryDirectory root;
    std::filesystem::create_directories(root.path() / "usr" / "bin");
    write_file(root.path() / "usr" / "bin" / "hello", "abc");
    std::filesystem::create_symlink("hello", root.path() / "usr" / "bin" / "hi");
    std::filesystem::create_directories(root.path() / "etc");

    const auto manifest = scan_package_root(root.path());
    REQUIRE(manifest);
    REQUIRE(manifest->size() == 5);
    CHECK(manifest->at(0).path == "etc");
    CHECK(manifest->at(1).path == "usr");
    CHECK(manifest->at(2).path == "usr/bin");

    const auto& hello = manifest->at(3);
    CHECK(hello.type == EntryType::File);
    CHECK(hello.size == 3);
    CHECK(hello.mode == 0644);
    CHECK(hello.owner == "root");
    CHECK(hello.sha256 == kpb::core::sha256_from_hex(
                              "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));

    const auto& hi = manifest->at(4);
    CHECK(hi.type == EntryType::Symlink);
    CHECK(hi.link_target == "hello");
    CHECK(hi.mode == 0777);

    CHECK(installed_size(*manifest) == 3);
}

TEST_CASE("an empty package root gives an empty manifest", "[package]") {
    const kpb::tests::TemporaryDirectory root;
    const auto manifest = scan_package_root(root.path());
    REQUIRE(manifest);
    CHECK(manifest->empty());
}

TEST_CASE("special permission bits are kept for post-processing to judge", "[package]") {
    const kpb::tests::TemporaryDirectory root;
    write_file(root.path() / "tool", "x",
               std::filesystem::perms::owner_all | std::filesystem::perms::set_uid);
    const auto manifest = scan_package_root(root.path());
    REQUIRE(manifest);
    CHECK(manifest->at(0).mode == 04700);
}

TEST_CASE("FIFOs are refused", "[package]") {
    const kpb::tests::TemporaryDirectory root;
    REQUIRE(::mkfifo((root.path() / "pipe").c_str(), 0644) == 0);
    const auto manifest = scan_package_root(root.path());
    REQUIRE_FALSE(manifest);
    CHECK(manifest.error().code() == ErrorCode::PackageForbiddenEntry);
}

TEST_CASE("paths that break the package path rules are refused", "[package]") {
    const kpb::tests::TemporaryDirectory root;
    write_file(root.path() / "bad\nname", "x");
    const auto manifest = scan_package_root(root.path());
    REQUIRE_FALSE(manifest);
    CHECK(manifest.error().code() == ErrorCode::PackageInvalidSourcePath);
}
