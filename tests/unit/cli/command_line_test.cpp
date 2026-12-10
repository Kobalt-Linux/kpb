// SPDX-License-Identifier: GPL-3.0-or-later
#include "command_line.hpp"

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "command_text.hpp"

using kpb::cli::CommandName;
using kpb::cli::parse_command_line;
using kpb::cli::ParsedCommandLine;

namespace {

auto parse(std::vector<std::string> arguments) {
    arguments.insert(arguments.begin(), "kpb");
    return parse_command_line(arguments);
}

} // namespace

TEST_CASE("global options go before or after the command (D151)", "[cli]") {
    const auto before = parse({"--root", "/mnt", "--yes", "install", "a.kpkg.tar.zst"});
    REQUIRE(before);
    CHECK(before->invocation.command == CommandName::Install);
    CHECK(before->invocation.global.root == "/mnt");
    CHECK(before->invocation.global.yes);
    CHECK(before->invocation.arguments == std::vector<std::string>{"a.kpkg.tar.zst"});

    const auto after = parse({"remove", "zlib", "--root=/mnt", "--config", "/tmp/kpb.conf"});
    REQUIRE(after);
    CHECK(after->invocation.global.root == "/mnt");
    CHECK(after->invocation.global.config == "/tmp/kpb.conf");
    CHECK(after->invocation.arguments == std::vector<std::string>{"zlib"});
}

TEST_CASE("command options are kept and -- ends the options", "[cli]") {
    const auto parsed = parse({"install", "--reinstall", "--", "--odd-name.kpkg.tar.zst"});
    REQUIRE(parsed);
    CHECK(parsed->invocation.has("--reinstall"));
    CHECK(parsed->invocation.arguments == std::vector<std::string>{"--odd-name.kpkg.tar.zst"});
}

TEST_CASE("help and version need no command", "[cli]") {
    CHECK(parse({"--help"})->request == ParsedCommandLine::Request::Help);
    CHECK(parse({"install", "-h"})->request == ParsedCommandLine::Request::Help);
    CHECK(parse({"--version"})->request == ParsedCommandLine::Request::Version);
}

TEST_CASE("usage errors are reported (D151)", "[cli]") {
    for (const auto& arguments : std::vector<std::vector<std::string>>{
             {},
             {"upgrade"},
             {"install"},
             {"history", "extra"},
             {"info", "a", "b"},
             {"query", "--bogus"},
             {"query", "--reinstall"},
             {"remove", "--break-deps", "--nocheck", "x"},
             {"build", "--keep", "--clean"},
             {"build", "--break-deps"},
             {"install", "--asdeps", "--asexplicit", "a.kpkg.tar.zst"},
             {"query", "--explicit", "zlib"},
             {"query", "--deps", "--orphans"},
             {"mark", "zlib"},
             {"mark", "--explicit", "--deps", "zlib"},
             {"--root"},
             {"clean", "extra"},
             {"verify", "--all"},
         }) {
        CAPTURE(arguments);
        const auto parsed = parse(arguments);
        REQUIRE_FALSE(parsed);
        CHECK_FALSE(parsed.error().empty());
    }
}

TEST_CASE("build --break-deps goes with --install (D157)", "[cli]") {
    const auto parsed = parse({"build", "--install", "--break-deps", "dir"});
    REQUIRE(parsed);
    CHECK(parsed->invocation.has("--install"));
    CHECK(parsed->invocation.arguments == std::vector<std::string>{"dir"});
}

TEST_CASE("the history gets the command line, quoted as in a shell (D160)", "[cli]") {
    const auto parsed = parse({"install", "my package.kpkg.tar.zst", "--yes"});
    REQUIRE(parsed);
    CHECK(parsed->invocation.command_text == "kpb install 'my package.kpkg.tar.zst' --yes");
    CHECK(kpb::cli::shell_quoted("it's") == R"('it'\''s')");
    CHECK(kpb::cli::shell_quoted("") == "''");
    CHECK(kpb::cli::shell_quoted("/usr/bin/a-b_c.d=1") == "/usr/bin/a-b_c.d=1");
    CHECK(kpb::cli::shell_quoted("$HOME") == "'$HOME'");
}

TEST_CASE("verify takes names and clean takes --all (D161, D171)", "[cli]") {
    const auto verify = parse({"verify", "zlib", "openssl"});
    REQUIRE(verify);
    CHECK(verify->invocation.command == CommandName::Verify);
    CHECK(verify->invocation.arguments.size() == 2);
    const auto clean = parse({"clean", "--all"});
    REQUIRE(clean);
    CHECK(clean->invocation.command == CommandName::Clean);
    CHECK(clean->invocation.has("--all"));
}
