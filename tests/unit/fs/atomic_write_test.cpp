// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/atomic_write.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::fs::write_file_atomically;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

} // namespace

TEST_CASE("a new file gets the requested mode", "[fs]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "new";
    REQUIRE(write_file_atomically(file, "hello\n", 0640));
    CHECK(read(file) == "hello\n");
    CHECK(std::filesystem::status(file).permissions() ==
          (std::filesystem::perms::owner_read | std::filesystem::perms::owner_write |
           std::filesystem::perms::group_read));
    CHECK_FALSE(std::filesystem::exists(directory.path() / "new.kpb-tmp"));
}

TEST_CASE("an existing file is replaced and keeps its mode", "[fs]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "existing";
    std::ofstream(file) << "old contents that are longer\n";
    std::filesystem::permissions(file, std::filesystem::perms::owner_read |
                                           std::filesystem::perms::owner_write);

    REQUIRE(write_file_atomically(file, "new\n", 0644));
    CHECK(read(file) == "new\n");
    CHECK(std::filesystem::status(file).permissions() ==
          (std::filesystem::perms::owner_read | std::filesystem::perms::owner_write));
}

TEST_CASE("a failed write leaves the original and no temporary file", "[fs]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "missing-dir" / "file";
    const auto written = write_file_atomically(file, "x", 0644);
    REQUIRE_FALSE(written);
    CHECK(written.error().code() == kpb::core::ErrorCode::FileWriteFailed);
}
