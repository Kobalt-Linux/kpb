// SPDX-License-Identifier: GPL-3.0-or-later
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "package/package_info_parser.hpp"
#include "package/package_info_writer.hpp"

using kpb::core::ErrorCode;
using kpb::package::parse_package_info;
using kpb::package::to_package_info_text;

namespace {

// The example from docs/spec/pacote.md, with an optdepend, a conflict and a
// replace added so that every key appears.
constexpr std::string_view example = "format = 1\n"
                                     "pkgname = zlib\n"
                                     "pkgver = 1.3.1-1\n"
                                     "pkgdesc = Biblioteca de compressão\n"
                                     "url = https://zlib.net\n"
                                     "arch = x86_64\n"
                                     "license = Zlib\n"
                                     "builddate = 1764280800\n"
                                     "packager = Nome <email>\n"
                                     "size = 412672\n"
                                     "depend = glibc\n"
                                     "depend = so:libc.so.6\n"
                                     "optdepend = gzip: command-line tool\n"
                                     "provide = so:libz.so.1\n"
                                     "conflict = zlib-ng<2.0\n"
                                     "replace = zlib-compat\n"
                                     "backup = etc/exemplo.conf\n";

/// The example with one line replaced (1-based), or removed when `line` is empty.
std::string with_line(std::size_t number, std::string_view line) {
    std::string result;
    std::size_t current = 1;
    std::size_t start = 0;
    while (start < example.size()) {
        const std::size_t end = example.find('\n', start);
        if (current == number) {
            if (!line.empty()) {
                result += line;
                result += '\n';
            }
        } else {
            result += example.substr(start, end - start + 1);
        }
        start = end + 1;
        ++current;
    }
    return result;
}

ErrorCode error_of(std::string_view text) {
    const auto info = parse_package_info(text);
    REQUIRE_FALSE(info);
    return info.error().code();
}

} // namespace

TEST_CASE(".KPKGINFO: the specification example is read", "[package]") {
    const auto info = parse_package_info(example);
    REQUIRE(info);
    CHECK(info->pkgname == "zlib");
    CHECK(info->version.to_string() == "1.3.1-1");
    CHECK(info->pkgdesc == "Biblioteca de compressão");
    CHECK(info->url == "https://zlib.net");
    CHECK(info->arch == "x86_64");
    CHECK(info->builddate == 1764280800);
    CHECK(info->packager == "Nome <email>");
    CHECK(info->size == 412672U);
    CHECK(info->licenses == std::vector<std::string>{"Zlib"});
    REQUIRE(info->depends.size() == 2);
    CHECK(info->depends[1].name() == "so:libc.so.6");
    REQUIRE(info->optdepends.size() == 1);
    CHECK(info->optdepends[0].name == "gzip");
    CHECK(info->optdepends[0].reason == "command-line tool");
    CHECK(info->provides.at(0).name() == "so:libz.so.1");
    CHECK(info->conflicts.at(0).to_string() == "zlib-ng<2.0");
    CHECK(info->replaces.at(0).name() == "zlib-compat");
    CHECK(info->backups == std::vector<std::string>{"etc/exemplo.conf"});
}

TEST_CASE(".KPKGINFO: writing and reading back gives the same text", "[package]") {
    const auto info = parse_package_info(example);
    REQUIRE(info);
    CHECK(to_package_info_text(*info) == example);
}

TEST_CASE("the final line break is optional", "[package]") {
    CHECK(parse_package_info(example.substr(0, example.size() - 1)));
}

TEST_CASE("optional keys may be left out", "[package]") {
    const std::string minimal = "format = 1\npkgname = a\npkgver = 1-1\npkgdesc = d\n"
                                "arch = any\nlicense = MIT\nbuilddate = 0\nsize = 0\n";
    const auto info = parse_package_info(minimal);
    REQUIRE(info);
    CHECK_FALSE(info->url);
    CHECK_FALSE(info->packager);
    CHECK(info->depends.empty());
    CHECK(to_package_info_text(*info) == minimal);
}

TEST_CASE("format must come first and be known", "[package]") {
    CHECK(error_of("") == ErrorCode::PackageInfoMissingKey);
    CHECK(error_of(with_line(1, "pkgname = zlib")) == ErrorCode::PackageInfoMissingKey);
    CHECK(error_of(with_line(1, "format = 2")) == ErrorCode::PackageInfoUnsupportedFormat);
    CHECK(error_of(std::string(example) + "format = 1\n") == ErrorCode::PackageInfoDuplicateKey);
}

TEST_CASE("required keys are enforced", "[package]") {
    CHECK(error_of(with_line(2, "")) == ErrorCode::PackageInfoMissingKey);  // pkgname
    CHECK(error_of(with_line(3, "")) == ErrorCode::PackageInfoMissingKey);  // pkgver
    CHECK(error_of(with_line(7, "")) == ErrorCode::PackageInfoMissingKey);  // license
    CHECK(error_of(with_line(10, "")) == ErrorCode::PackageInfoMissingKey); // size
}

TEST_CASE("malformed lines are rejected", "[package]") {
    CHECK(error_of(with_line(5, "url=https://zlib.net")) == ErrorCode::PackageInfoInvalidLine);
    CHECK(error_of(with_line(5, " = value")) == ErrorCode::PackageInfoInvalidLine);
    CHECK(error_of(with_line(5, "url = a\tb")) == ErrorCode::PackageInfoInvalidLine);
    CHECK(error_of(with_line(5, "url = https://zlib.net\r")) == ErrorCode::PackageInfoInvalidLine);
    CHECK(error_of("format = 1\n\npkgname = zlib\n") == ErrorCode::PackageInfoInvalidLine);
}

TEST_CASE("unknown and repeated keys are rejected", "[package]") {
    CHECK(error_of(with_line(5, "homepage = https://zlib.net")) ==
          ErrorCode::PackageInfoUnknownKey);
    CHECK(error_of(with_line(5, "# a comment")) == ErrorCode::PackageInfoInvalidLine);
    CHECK(error_of(std::string(example) + "pkgname = other\n") ==
          ErrorCode::PackageInfoDuplicateKey);
}

TEST_CASE("errors point at the offending line", "[package]") {
    const auto info = parse_package_info(with_line(6, "arch = x86-64"));
    REQUIRE_FALSE(info);
    CHECK(info.error().code() == ErrorCode::PackageInfoInvalidValue);
    CHECK(info.error().params() == std::vector<std::string>{"6", "arch", "x86-64"});
}

TEST_CASE("values are checked against their rules", "[package]") {
    for (const auto& [line, text] : std::initializer_list<std::pair<std::size_t, std::string_view>>{
             {2, "pkgname = libsigc++"},
             {3, "pkgver = 1.3.1"},
             {3, "pkgver = 0:1.3.1-1"},
             {6, "arch = x86-64"},
             {7, "license = MIT OR Apache-2.0"},
             {8, "builddate = -1"},
             {10, "size = 4k"},
             {11, "depend = glibc>=2.40~rc1"},
             {13, "optdepend = gzip"},
             {13, "optdepend = gzip: "},
             {14, "provide = sh>=5"},
             {17, "backup = /etc/exemplo.conf"},
         }) {
        INFO(text);
        CHECK(error_of(with_line(line, text)) == ErrorCode::PackageInfoInvalidValue);
    }
}

TEST_CASE("provide accepts '=' or no version", "[package]") {
    const auto info = parse_package_info(with_line(14, "provide = sh=5.2"));
    REQUIRE(info);
    CHECK(info->provides.at(0).to_string() == "sh=5.2");
}
