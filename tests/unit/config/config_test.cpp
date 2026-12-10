// SPDX-License-Identifier: GPL-3.0-or-later
#include <array>
#include <fstream>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "config/build_config.hpp"
#include "config/config_file.hpp"
#include "config/config_file_parser.hpp"
#include "config/general_config.hpp"
#include "temporary_directory.hpp"

using kpb::config::parse_build_config;
using kpb::config::parse_config;
using kpb::core::ErrorCode;

namespace {

constexpr std::array<std::string_view, 2> keys = {"CFLAGS", "PKGDEST"};

auto parse(std::string_view text) {
    return parse_config({.file_name = "test.conf", .text = text}, keys);
}

auto parse_build(std::string_view text) {
    return parse_build_config({.file_name = "build.conf", .text = text});
}

} // namespace

TEST_CASE("KEY = value lines are read, comments and blanks skipped (D148)", "[config]") {
    const auto values = parse("# flags\n\n  CFLAGS =  -O2 -pipe  \nPKGDEST=/var/cache\n  # end");
    REQUIRE(values);
    CHECK(values->at("CFLAGS") == "-O2 -pipe");
    CHECK(values->at("PKGDEST") == "/var/cache");
}

TEST_CASE("an empty value is allowed", "[config]") {
    const auto values = parse("CFLAGS =\n");
    REQUIRE(values);
    CHECK(values->at("CFLAGS").empty());
}

TEST_CASE("malformed lines, unknown and repeated keys are errors", "[config]") {
    CHECK(parse("CFLAGS -O2\n").error().code() == ErrorCode::ConfigInvalidLine);
    CHECK(parse("cflags = -O2\n").error().code() == ErrorCode::ConfigInvalidLine);
    CHECK(parse("= -O2\n").error().code() == ErrorCode::ConfigInvalidLine);

    const auto unknown = parse("\nCFLAG = -O2\n");
    CHECK(unknown.error().code() == ErrorCode::ConfigUnknownKey);
    CHECK(unknown.error().params() == std::vector<std::string>{"test.conf", "2", "CFLAG"});

    CHECK(parse("CFLAGS = a\nCFLAGS = b\n").error().code() == ErrorCode::ConfigDuplicateKey);
}

TEST_CASE("every build.conf key is read (D149)", "[config]") {
    const auto config = parse_build(R"(CFLAGS = -O2
CXXFLAGS = -O2 -std=c++23
LDFLAGS = -Wl,-O1
MAKEFLAGS = -j8
BUILDDIR = /var/tmp
PKGDEST = /srv/packages
SRCDEST = /srv/sources
PACKAGER = Kobalt Builder <builder@example.org>
COMPRESSION_LEVEL = 3
OPTIONS = !strip check  !staticlibs
)");
    REQUIRE(config);
    CHECK(config->cflags == "-O2");
    CHECK(config->cxxflags == "-O2 -std=c++23");
    CHECK(config->ldflags == "-Wl,-O1");
    CHECK(config->makeflags == "-j8");
    CHECK(config->build_root == "/var/tmp");
    CHECK(config->package_destination == "/srv/packages");
    CHECK(config->source_cache == "/srv/sources");
    CHECK(config->packager == "Kobalt Builder <builder@example.org>");
    CHECK(config->compression_level == 3);
    CHECK(config->options.strip == false);
    CHECK(config->options.check == true);
    CHECK(config->options.staticlibs == false);
    CHECK_FALSE(config->options.docs);
}

TEST_CASE("bad build.conf values are errors", "[config]") {
    for (const std::string_view text :
         {"BUILDDIR = var/tmp", "COMPRESSION_LEVEL = 0", "COMPRESSION_LEVEL = 23",
          "COMPRESSION_LEVEL = 3x", "OPTIONS = lto", "OPTIONS = strip !strip"}) {
        CHECK(parse_build(text).error().code() == ErrorCode::ConfigInvalidValue);
    }
}

TEST_CASE("the user's build.conf overrides the system's key by key (D150)", "[config]") {
    const auto system = parse_build("CFLAGS = -O2\nPACKAGER = System\nOPTIONS = !docs\n");
    const auto user = parse_build("PACKAGER = Me <me@example.org>\nOPTIONS = !strip\n");
    REQUIRE(system);
    REQUIRE(user);
    kpb::config::BuildConfig merged = *system;
    kpb::config::apply_overlay(merged, *user);
    CHECK(merged.cflags == "-O2");
    CHECK(merged.packager == "Me <me@example.org>");
    CHECK(merged.options.docs == false);
    CHECK(merged.options.strip == false);
}

TEST_CASE("kpb.conf has no keys in the 1st milestone (D149)", "[config]") {
    CHECK(kpb::config::parse_general_config({.file_name = "kpb.conf", .text = "# nothing\n"}));
    CHECK(kpb::config::parse_general_config({.file_name = "kpb.conf", .text = "ARCH = x86_64\n"})
              .error()
              .code() == ErrorCode::ConfigUnknownKey);
}

TEST_CASE("a missing configuration file means the defaults", "[config]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto missing = kpb::config::read_config_file(directory.path() / "build.conf");
    REQUIRE(missing);
    CHECK_FALSE(*missing);

    std::ofstream(directory.path() / "build.conf") << "CFLAGS = -O2\n";
    const auto present = kpb::config::read_config_file(directory.path() / "build.conf");
    REQUIRE(present);
    CHECK(*present == "CFLAGS = -O2\n");
}
