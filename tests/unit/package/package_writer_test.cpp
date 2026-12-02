// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_writer.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "package/capability_xattr.hpp"
#include "package/manifest_writer.hpp"
#include "package/package_file.hpp"
#include "package/package_info_parser.hpp"
#include "package/package_root_scanner.hpp"
#include "temporary_directory.hpp"
#include "test_archive.hpp"

using kpb::core::ErrorCode;
using kpb::package::ManifestEntry;
using kpb::package::PackageContents;
using kpb::package::PackageFile;
using kpb::package::PackageInfo;
using kpb::package::write_package;

namespace {

/// A $pkgdir with a directory, an executable and a symlink.
struct PackageRoot {
    kpb::tests::TemporaryDirectory directory;
    std::filesystem::path root = directory.path() / "pkg";
    std::filesystem::path output = directory.path() / "sample-1.0-1-x86_64.kpkg.tar.zst";

    PackageRoot() {
        std::filesystem::create_directories(root / "usr" / "bin");
        std::ofstream(root / "usr" / "bin" / "hello", std::ios::binary) << "#!/bin/sh\necho hi\n";
        std::filesystem::permissions(
            root / "usr" / "bin" / "hello",
            std::filesystem::perms::owner_all | std::filesystem::perms::group_read |
                std::filesystem::perms::group_exec | std::filesystem::perms::others_read |
                std::filesystem::perms::others_exec);
        std::filesystem::create_symlink("hello", root / "usr" / "bin" / "hi");
    }
};

PackageInfo sample_info() {
    return kpb::package::parse_package_info(kpb::tests::package_info_for("sample")).value();
}

std::vector<ManifestEntry> scan(const std::filesystem::path& root) {
    return kpb::package::scan_package_root(root).value();
}

/// Collects what a package delivers, file contents included.
class CollectingSink final : public kpb::package::PayloadSink {
public:
    std::vector<std::string> paths;
    std::string last_file;

    kpb::core::Expected<void> add_directory(const ManifestEntry& entry) override {
        paths.push_back(entry.path);
        return {};
    }
    kpb::core::Expected<void> add_symlink(const ManifestEntry& entry) override {
        paths.push_back(entry.path);
        return {};
    }
    kpb::core::Expected<void> begin_file(const ManifestEntry& entry) override {
        paths.push_back(entry.path);
        last_file.clear();
        return {};
    }
    kpb::core::Expected<void> write_file_data(std::span<const std::uint8_t> data) override {
        last_file.append(reinterpret_cast<const char*>(data.data()), data.size());
        return {};
    }
    kpb::core::Expected<void> end_file(const ManifestEntry& /*entry*/) override { return {}; }
};

} // namespace

TEST_CASE("a written package is read back unchanged", "[package]") {
    const PackageRoot package;
    const PackageInfo info = sample_info();
    const auto manifest = scan(package.root);
    const std::optional<std::string> script = "post_install() { :; }\n";

    REQUIRE(write_package(
        package.output,
        {.info = info, .manifest = manifest, .install_script = script, .source_root = package.root},
        3));

    auto read_back = PackageFile::open(package.output);
    REQUIRE(read_back);
    CHECK(read_back->info().pkgname == "sample");
    CHECK(kpb::package::to_manifest_text(read_back->manifest()) ==
          kpb::package::to_manifest_text(manifest));
    CHECK(read_back->install_script() == script);

    CollectingSink sink;
    REQUIRE(read_back->read_payload(sink));
    CHECK(sink.paths == std::vector<std::string>{"usr", "usr/bin", "usr/bin/hello", "usr/bin/hi"});
    CHECK(sink.last_file == "#!/bin/sh\necho hi\n");
    CHECK_FALSE(std::filesystem::exists(package.output.string() + ".part"));
}

TEST_CASE("the zstd frame carries its content checksum", "[package]") {
    const PackageRoot package;
    const PackageInfo info = sample_info();
    const auto manifest = scan(package.root);
    REQUIRE(write_package(package.output, {.info = info,
                                           .manifest = manifest,
                                           .install_script = std::nullopt,
                                           .source_root = package.root}));

    std::array<char, 5> header{};
    std::ifstream(package.output, std::ios::binary).read(header.data(), header.size());
    const std::array<std::uint8_t, 4> zstd_magic = {0x28, 0xB5, 0x2F, 0xFD};
    for (std::size_t index = 0; index < zstd_magic.size(); ++index) {
        CHECK(static_cast<std::uint8_t>(header.at(index)) == zstd_magic.at(index));
    }
    // Frame header descriptor, bit 2: Content_Checksum_flag (D53).
    CHECK((static_cast<std::uint8_t>(header.at(4)) & 0x04U) != 0);
}

TEST_CASE("mtimes are capped at the build date", "[package]") {
    const PackageRoot package;
    const PackageInfo info = sample_info();
    const auto future =
        std::filesystem::file_time_type::clock::now() + std::chrono::hours(24 * 365);
    std::filesystem::last_write_time(package.root / "usr" / "bin" / "hello", future);

    const auto manifest = scan(package.root);
    REQUIRE(write_package(package.output, {.info = info,
                                           .manifest = manifest,
                                           .install_script = std::nullopt,
                                           .source_root = package.root}));

    CHECK(kpb::tests::archive_mtime_of(package.output, "usr/bin/hello") == info.builddate);
    CHECK(kpb::tests::archive_mtime_of(package.output, ".KPKGINFO") == info.builddate);
}

TEST_CASE("capabilities are also written as a pax xattr", "[package]") {
    const PackageRoot package;
    const PackageInfo info = sample_info();
    auto manifest = scan(package.root);
    manifest.at(2).caps = "cap_net_raw+ep";

    REQUIRE(write_package(package.output, {.info = info,
                                           .manifest = manifest,
                                           .install_script = std::nullopt,
                                           .source_root = package.root}));

    const auto xattr =
        kpb::tests::archive_xattr_of(package.output, "usr/bin/hello", "security.capability");
    CHECK(xattr == kpb::package::capability_xattr_from_text("cap_net_raw+ep").value());
    CHECK(PackageFile::open(package.output).value().manifest().at(2).caps == "cap_net_raw+ep");
}

TEST_CASE("a file changed after the scan stops the writing", "[package]") {
    const PackageRoot package;
    const PackageInfo info = sample_info();
    const auto manifest = scan(package.root);
    std::ofstream(package.root / "usr" / "bin" / "hello", std::ios::binary)
        << "changed!!!!!!!!!!!\n";

    const auto written = write_package(package.output, {.info = info,
                                                        .manifest = manifest,
                                                        .install_script = std::nullopt,
                                                        .source_root = package.root});
    REQUIRE_FALSE(written);
    CHECK(written.error().code() == ErrorCode::PackageSourceChanged);
    // Nothing is left behind under either name.
    CHECK_FALSE(std::filesystem::exists(package.output));
    CHECK_FALSE(std::filesystem::exists(package.output.string() + ".part"));
}

TEST_CASE("a manifest that .FILES would not accept is refused", "[package]") {
    const PackageRoot package;
    const PackageInfo info = sample_info();
    auto manifest = scan(package.root);
    std::swap(manifest.at(0), manifest.at(1)); // out of byte order

    const auto written = write_package(package.output, {.info = info,
                                                        .manifest = manifest,
                                                        .install_script = std::nullopt,
                                                        .source_root = package.root});
    REQUIRE_FALSE(written);
    CHECK(written.error().code() == ErrorCode::PackageInvalidContents);
}
