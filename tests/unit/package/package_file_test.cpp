// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_file.hpp"

#include <array>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"
#include "test_archive.hpp"

using kpb::core::ErrorCode;
using kpb::package::ManifestEntry;
using kpb::package::PackageFile;
using kpb::tests::directory_entry;
using kpb::tests::file_entry;
using kpb::tests::symlink_entry;
using kpb::tests::TestEntry;

namespace {

/// Records what the reader hands over.
class RecordingSink final : public kpb::package::PayloadSink {
public:
    std::vector<std::string> events;
    std::string current_data;

    kpb::core::Expected<void> add_directory(const ManifestEntry& entry) override {
        events.push_back("dir " + entry.path);
        return {};
    }
    kpb::core::Expected<void> add_symlink(const ManifestEntry& entry) override {
        events.push_back("link " + entry.path);
        return {};
    }
    kpb::core::Expected<void> begin_file(const ManifestEntry& entry) override {
        events.push_back("begin " + entry.path);
        current_data.clear();
        return {};
    }
    kpb::core::Expected<void> write_file_data(std::span<const std::uint8_t> data) override {
        current_data.append(reinterpret_cast<const char*>(data.data()), data.size());
        return {};
    }
    kpb::core::Expected<void> end_file(const ManifestEntry& entry) override {
        events.push_back("end " + entry.path + " = " + current_data);
        return {};
    }
};

std::vector<TestEntry> sample_payload() {
    return {directory_entry("usr"), directory_entry("usr/bin"),
            file_entry("usr/bin/hello", "#!/bin/sh\necho hello\n", 0755),
            symlink_entry("usr/bin/hi", "hello")};
}

/// Writes the entries to a package file in `directory` and returns its path.
std::filesystem::path
write_package(const kpb::tests::TemporaryDirectory& directory, std::span<const TestEntry> entries,
              kpb::tests::TestCompression compression = kpb::tests::TestCompression::Zstd,
              kpb::tests::TestTarFormat format = kpb::tests::TestTarFormat::PaxRestricted) {
    const auto file = directory.path() / "sample-1.0-1-x86_64.kpkg.tar.zst";
    kpb::tests::write_test_archive(file, entries, compression, format);
    return file;
}

ErrorCode open_error(const std::filesystem::path& file) {
    const auto package = PackageFile::open(file);
    REQUIRE_FALSE(package);
    return package.error().code();
}

ErrorCode payload_error(const std::filesystem::path& file) {
    auto package = PackageFile::open(file);
    REQUIRE(package);
    RecordingSink sink;
    const auto read = package->read_payload(sink);
    REQUIRE_FALSE(read);
    return read.error().code();
}

/// A valid package whose payload entries are changed after .FILES was made.
std::vector<TestEntry> tampered(const std::function<void(std::vector<TestEntry>&)>& change) {
    std::vector<TestEntry> entries = kpb::tests::valid_package_entries(sample_payload());
    change(entries);
    return entries;
}

} // namespace

TEST_CASE("a valid package is read in order", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = write_package(directory, kpb::tests::valid_package_entries(sample_payload()));

    auto package = PackageFile::open(file);
    REQUIRE(package);
    CHECK(package->info().pkgname == "sample");
    CHECK(package->manifest().size() == 4);
    CHECK_FALSE(package->install_script());

    RecordingSink sink;
    REQUIRE(package->read_payload(sink));
    CHECK(sink.events == std::vector<std::string>{
                             "dir usr",
                             "dir usr/bin",
                             "begin usr/bin/hello",
                             "end usr/bin/hello = #!/bin/sh\necho hello\n",
                             "link usr/bin/hi",
                         });
}

TEST_CASE("an install script after .FILES is read", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    auto entries = kpb::tests::valid_package_entries(sample_payload());
    entries.insert(entries.begin() + 2, file_entry(".INSTALL", "post_install() { :; }\n"));
    auto package = PackageFile::open(write_package(directory, entries));
    REQUIRE(package);
    CHECK(package->install_script() == "post_install() { :; }\n");

    RecordingSink sink;
    CHECK(package->read_payload(sink));
}

TEST_CASE("a package without payload is valid", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    auto package =
        PackageFile::open(write_package(directory, kpb::tests::valid_package_entries({})));
    REQUIRE(package);
    RecordingSink sink;
    CHECK(package->read_payload(sink));
    CHECK(sink.events.empty());
}

TEST_CASE("the payload can be read only once", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    auto package = PackageFile::open(
        write_package(directory, kpb::tests::valid_package_entries(sample_payload())));
    REQUIRE(package);
    RecordingSink sink;
    REQUIRE(package->read_payload(sink));
    CHECK(package->read_payload(sink).error().code() == ErrorCode::PackagePayloadConsumed);
}

TEST_CASE("only zstd and pax-readable tar are accepted", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto entries = kpb::tests::valid_package_entries(sample_payload());

    // Only the zstd decompressor is enabled, so another compression fails as soon as
    // the archive is opened: no other decompressor ever runs on untrusted input.
    CHECK(open_error(write_package(directory, entries, kpb::tests::TestCompression::Gzip)) ==
          ErrorCode::PackageArchiveFailed);
    CHECK(open_error(write_package(directory, entries, kpb::tests::TestCompression::Zstd,
                                   kpb::tests::TestTarFormat::Gnu)) ==
          ErrorCode::PackageInvalidContainer);
}

TEST_CASE("metadata must come first, in order", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    auto entries = kpb::tests::valid_package_entries(sample_payload());
    std::swap(entries[0], entries[1]);
    CHECK(open_error(write_package(directory, entries)) == ErrorCode::PackageMissingMetadata);

    const std::array<TestEntry, 1> info_only = {
        file_entry(".KPKGINFO", kpb::tests::package_info_for("sample"))};
    CHECK(open_error(write_package(directory, info_only)) == ErrorCode::PackageMissingMetadata);
}

TEST_CASE("oversized metadata is refused", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    auto entries = kpb::tests::valid_package_entries(sample_payload());
    entries[0].content += std::string(std::size_t{1024} * 1024, 'x');
    CHECK(open_error(write_package(directory, entries)) == ErrorCode::PackageMetadataTooLarge);
}

TEST_CASE("a file whose contents changed is caught by its hash", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto entries = tampered([](auto& entries) {
        entries[4].content = "#!/bin/sh\necho HELLO\n"; // same size, different bytes
    });
    auto package = PackageFile::open(write_package(directory, entries));
    REQUIRE(package);
    RecordingSink sink;
    const auto read = package->read_payload(sink);
    REQUIRE_FALSE(read);
    CHECK(read.error().code() == ErrorCode::PackageHashMismatch);
    // The untrusted file was never confirmed to the sink.
    CHECK(sink.events.back() == "begin usr/bin/hello");
}

TEST_CASE("every header field is compared with .FILES", "[package]") {
    const kpb::tests::TemporaryDirectory directory;

    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries[4].content += "!";
                                      }))) == ErrorCode::PackageManifestMismatch); // size
    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries[4].mode = 0700;
                                      }))) == ErrorCode::PackageManifestMismatch);
    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries[4].owner = "nobody";
                                      }))) == ErrorCode::PackageManifestMismatch);
    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries[5].link_target = "elsewhere";
                                      }))) == ErrorCode::PackageManifestMismatch);
    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries[4].path = "usr/bin/other";
                                      }))) == ErrorCode::PackageManifestMismatch);
}

TEST_CASE("entries must match .FILES one to one", "[package]") {
    const kpb::tests::TemporaryDirectory directory;

    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries.push_back(file_entry("usr/bin/extra", "x"));
                                      }))) == ErrorCode::PackageUnlistedEntry);
    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries.pop_back();
                                      }))) == ErrorCode::PackageMissingEntry);
}

TEST_CASE("hardlinks and special files are forbidden", "[package]") {
    const kpb::tests::TemporaryDirectory directory;

    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries[5].kind = TestEntry::Kind::Hardlink;
                                          entries[5].link_target = "usr/bin/hello";
                                      }))) == ErrorCode::PackageForbiddenEntry);
    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries[5].kind = TestEntry::Kind::Fifo;
                                      }))) == ErrorCode::PackageForbiddenEntry);
}

TEST_CASE("a directory may carry one trailing slash in the archive", "[package]") {
    const kpb::tests::TemporaryDirectory directory;
    auto package = PackageFile::open(
        write_package(directory, tampered([](auto& entries) { entries[2].path = "usr/"; })));
    REQUIRE(package);
    RecordingSink sink;
    CHECK(package->read_payload(sink));

    CHECK(payload_error(write_package(directory, tampered([](auto& entries) {
                                          entries[4].path = "usr/bin/hello/";
                                      }))) == ErrorCode::PackageManifestMismatch);
}
