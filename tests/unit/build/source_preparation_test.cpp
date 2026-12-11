// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/source_preparation.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "build/source_archive.hpp"
#include "temporary_directory.hpp"
#include "test_archive.hpp"

using kpb::build::extract_archive;
using kpb::build::is_extractable_archive;
using kpb::build::prepare_sources;
using kpb::core::ErrorCode;
using kpb::tests::TestCompression;
using kpb::tests::TestEntry;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

TestEntry hardlink_entry(std::string path, std::string source) {
    return {.path = std::move(path),
            .kind = TestEntry::Kind::Hardlink,
            .mode = 0644,
            .owner = "root",
            .group = "root",
            .content = {},
            .link_target = std::move(source),
            .caps = std::nullopt};
}

/// A directory with the archives and a $srcdir to extract into.
class ExtractionTest {
public:
    ExtractionTest() { std::filesystem::create_directory(srcdir()); }

    [[nodiscard]] std::filesystem::path srcdir() const { return directory_.path() / "src"; }

    [[nodiscard]] std::filesystem::path archive(const std::vector<TestEntry>& entries) const {
        const std::filesystem::path file = directory_.path() / "source.tar.gz";
        kpb::tests::write_test_archive(file, entries, TestCompression::Gzip);
        return file;
    }

    [[nodiscard]] auto extract(const std::vector<TestEntry>& entries) const {
        const kpb::fetch::FetchedSource source{
            .name = "source.tar.gz", .file = archive(entries), .extract = true};
        return extract_archive(source, srcdir());
    }

    [[nodiscard]] std::filesystem::path outside() const { return directory_.path() / "outside"; }

private:
    kpb::tests::TemporaryDirectory directory_;
};

} // namespace

TEST_CASE("archives are recognized by their name", "[build]") {
    CHECK(is_extractable_archive("zlib-1.3.1.tar.xz"));
    CHECK(is_extractable_archive("a.tar.gz"));
    CHECK(is_extractable_archive("a.tgz"));
    CHECK(is_extractable_archive("a.zip"));
    CHECK_FALSE(is_extractable_archive("a.tar."));
    CHECK_FALSE(is_extractable_archive("a.tar"));
    CHECK_FALSE(is_extractable_archive("fix.patch"));
}

TEST_CASE("an archive is extracted into $srcdir", "[build]") {
    const ExtractionTest test;
    const auto extracted =
        test.extract({kpb::tests::directory_entry("zlib-1.3.1"),
                      kpb::tests::file_entry("zlib-1.3.1/configure", "#!/bin/sh\n", 0755),
                      hardlink_entry("zlib-1.3.1/configure.copy", "zlib-1.3.1/configure"),
                      kpb::tests::symlink_entry("zlib-1.3.1/link", "/etc/passwd")});
    REQUIRE(extracted);
    CHECK(read(test.srcdir() / "zlib-1.3.1/configure") == "#!/bin/sh\n");
    CHECK(read(test.srcdir() / "zlib-1.3.1/configure.copy") == "#!/bin/sh\n");
    CHECK(std::filesystem::read_symlink(test.srcdir() / "zlib-1.3.1/link") == "/etc/passwd");
    const auto permissions =
        std::filesystem::status(test.srcdir() / "zlib-1.3.1/configure").permissions();
    CHECK((permissions & std::filesystem::perms::owner_exec) != std::filesystem::perms::none);
}

TEST_CASE("an archive cannot write outside $srcdir", "[build]") {
    const ExtractionTest test;
    const std::vector<std::vector<TestEntry>> attacks = {
        {kpb::tests::file_entry("../outside", "x")},
        {kpb::tests::file_entry("a/../../outside", "x")},
        {kpb::tests::file_entry("/tmp/outside", "x")},
        {kpb::tests::file_entry("inside", "x"), hardlink_entry("copy", "../outside")},
        {kpb::tests::symlink_entry("escape", ".."), kpb::tests::file_entry("escape/outside", "x")},
    };
    for (const auto& entries : attacks) {
        const auto extracted = test.extract(entries);
        REQUIRE_FALSE(extracted);
        CHECK(extracted.error().code() == ErrorCode::SourceExtractionFailed);
        CHECK_FALSE(std::filesystem::exists(test.outside()));
    }
}

TEST_CASE("every source is copied to $srcdir and archives are extracted (D126, D193)", "[build]") {
    const ExtractionTest test;
    const auto archive = test.archive({kpb::tests::file_entry("inner.txt", "inner\n")});
    const auto copy = archive.parent_path() / "kept.tar.gz";
    std::filesystem::copy_file(archive, copy);
    const std::filesystem::path patch = archive.parent_path() / "fix.patch";
    std::ofstream(patch) << "patch\n";

    const std::vector<kpb::fetch::FetchedSource> sources = {
        {.name = "source.tar.gz", .file = archive, .extract = true},
        {.name = "kept.tar.gz", .file = copy, .extract = false},
        {.name = "fix.patch", .file = patch, .extract = true},
    };
    REQUIRE(prepare_sources(sources, test.srcdir()));
    CHECK(std::filesystem::is_regular_file(
        std::filesystem::symlink_status(test.srcdir() / "source.tar.gz")));
    CHECK(read(test.srcdir() / "kept.tar.gz") == read(copy));
    // Writing to the copy leaves the source as it was.
    std::ofstream(test.srcdir() / "kept.tar.gz", std::ios::app) << "changed";
    CHECK(read(test.srcdir() / "kept.tar.gz") != read(copy));
    CHECK(read(test.srcdir() / "fix.patch") == "patch\n");
    CHECK(read(test.srcdir() / "inner.txt") == "inner\n");
}
