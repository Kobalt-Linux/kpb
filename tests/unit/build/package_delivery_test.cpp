// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/package_delivery.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>

#include "temporary_directory.hpp"
#include "test_archive.hpp"
#include "test_package.hpp"

using kpb::build::deliver_package;
using kpb::core::ErrorCode;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

/// A build directory with a valid package and its log, and a PKGDEST.
struct DeliveryTest {
    kpb::tests::TemporaryDirectory directory;
    std::filesystem::path build = directory.path() / "build";
    std::filesystem::path destination = directory.path() / "pkgdest";
    std::filesystem::path package;
    std::filesystem::path log = build / "build.log";

    DeliveryTest() {
        std::filesystem::create_directories(build);
        kpb::tests::TestPackage tool;
        tool.name = "tool";
        tool.payload = {kpb::tests::directory_entry("usr"),
                        kpb::tests::file_entry("usr/tool", "x")};
        package = kpb::tests::write_test_package(build, tool);
        std::ofstream(log) << "build output\n";
    }

    [[nodiscard]] auto deliver() const {
        return deliver_package({.package = package, .log = log, .destination = destination});
    }
};

} // namespace

TEST_CASE("the package and its log are delivered to PKGDEST (D35)", "[build]") {
    const DeliveryTest test;
    const auto delivered = test.deliver();
    REQUIRE(delivered);
    CHECK(std::filesystem::exists(delivered->package));
    CHECK(read(delivered->log) == "build output\n");
}

TEST_CASE("a log that is a symlink is not delivered (D185)", "[build]") {
    const DeliveryTest test;
    const std::filesystem::path secret = test.directory.path() / "secret";
    std::ofstream(secret) << "ROOT-ONLY-SECRET\n";
    std::filesystem::remove(test.log);
    std::filesystem::create_symlink(secret, test.log);

    const auto delivered = test.deliver();
    REQUIRE_FALSE(delivered);
    CHECK(delivered.error().code() == ErrorCode::BuildOutputUnsafe);
    CHECK_FALSE(std::filesystem::exists(test.destination / "tool-1.0-1.log"));
}

TEST_CASE("a log that is a hard link to another file is not delivered (D185)", "[build]") {
    const DeliveryTest test;
    const std::filesystem::path secret = test.directory.path() / "secret";
    std::ofstream(secret) << "ROOT-ONLY-SECRET\n";
    std::filesystem::remove(test.log);
    std::filesystem::create_hard_link(secret, test.log);

    const auto delivered = test.deliver();
    REQUIRE_FALSE(delivered);
    CHECK(delivered.error().code() == ErrorCode::BuildOutputUnsafe);
}

TEST_CASE("a package that is a symlink is not delivered (D185)", "[build]") {
    const DeliveryTest test;
    const std::filesystem::path real = test.directory.path() / "real.kpkg.tar.zst";
    std::filesystem::rename(test.package, real);
    std::filesystem::create_symlink(real, test.package);

    const auto delivered = test.deliver();
    REQUIRE_FALSE(delivered);
    CHECK(delivered.error().code() == ErrorCode::BuildOutputUnsafe);
}

TEST_CASE("a FIFO as the log is refused without blocking (D185)", "[build]") {
    const DeliveryTest test;
    std::filesystem::remove(test.log);
    REQUIRE(::mkfifo(test.log.c_str(), 0600) == 0);
    const auto delivered = test.deliver();
    REQUIRE_FALSE(delivered);
    CHECK(delivered.error().code() == ErrorCode::BuildOutputUnsafe);
}
