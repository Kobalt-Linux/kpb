// SPDX-License-Identifier: GPL-3.0-or-later
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "core/hex.hpp"
#include "package/manifest_parser.hpp"
#include "package/manifest_writer.hpp"

using kpb::core::ErrorCode;
using kpb::package::EntryType;
using kpb::package::parse_manifest;
using kpb::package::to_manifest_text;

namespace {

const std::string hash_a = std::string(62, 'a') + "01";
const std::string hash_b = std::string(62, 'b') + "02";

// The example from docs/spec/pacote.md, with real hashes.
const std::string example = "d\t0755\troot\troot\t0\t-\t-\tusr\n"
                            "d\t0755\troot\troot\t0\t-\t-\tusr/bin\n"
                            "f\t0755\troot\troot\t72104\t" +
                            hash_a +
                            "\tcap_net_raw+ep\tusr/bin/ping\n"
                            "d\t0755\troot\troot\t0\t-\t-\tusr/lib\n"
                            "l\t0777\troot\troot\t0\tlibz.so.1.3.1\t-\tusr/lib/libz.so.1\n"
                            "f\t0644\troot\troot\t108632\t" +
                            hash_b +
                            "\t-\tusr/lib/libz.so.1.3.1\n"
                            "d\t0755\troot\troot\t0\t-\t-\tvar\n"
                            "d\t0755\troot\troot\t0\t-\t-\tvar/lib\n"
                            "d\t0700\tpostgres\tpostgres\t0\t-\t-\tvar/lib/postgres\n";

ErrorCode error_of(const std::string& text) {
    const auto entries = parse_manifest(text);
    REQUIRE_FALSE(entries);
    return entries.error().code();
}

std::string line_with(std::string_view type, std::string_view mode, std::string_view size,
                      std::string_view content, std::string_view caps, std::string_view path) {
    return "d\t0755\troot\troot\t0\t-\t-\tusr\n" + std::string(type) + '\t' + std::string(mode) +
           "\troot\troot\t" + std::string(size) + '\t' + std::string(content) + '\t' +
           std::string(caps) + '\t' + std::string(path) + '\n';
}

} // namespace

TEST_CASE(".FILES: the specification example is read", "[package]") {
    const auto entries = parse_manifest(example);
    REQUIRE(entries);
    REQUIRE(entries->size() == 9);

    const auto& ping = entries->at(2);
    CHECK(ping.type == EntryType::File);
    CHECK(ping.mode == 0755);
    CHECK(ping.size == 72104U);
    CHECK(ping.caps == "cap_net_raw+ep");
    CHECK(ping.path == "usr/bin/ping");

    CHECK(ping.sha256 == kpb::core::sha256_from_hex(hash_a));

    const auto& link = entries->at(4);
    CHECK(link.type == EntryType::Symlink);
    CHECK(link.link_target == "libz.so.1.3.1");
    CHECK_FALSE(link.sha256);

    const auto& postgres = entries->at(8);
    CHECK(postgres.owner == "postgres");
    CHECK(postgres.mode == 0700);
}

TEST_CASE(".FILES: writing and reading back gives the same text", "[package]") {
    const auto entries = parse_manifest(example);
    REQUIRE(entries);
    CHECK(to_manifest_text(*entries) == example);
}

TEST_CASE("an empty manifest is valid", "[package]") {
    const auto entries = parse_manifest("");
    REQUIRE(entries);
    CHECK(entries->empty());
}

TEST_CASE("lines must have exactly eight fields", "[package]") {
    CHECK(error_of("d\t0755\troot\troot\t0\t-\tusr\n") == ErrorCode::ManifestInvalidLine);
    CHECK(error_of("d\t0755\troot\troot\t0\t-\t-\tusr\textra\n") == ErrorCode::ManifestInvalidLine);
    CHECK(error_of("d\t0755\troot\troot\t0\t-\t-\tusr\n\n") == ErrorCode::ManifestInvalidLine);
}

TEST_CASE("each field is checked", "[package]") {
    CHECK(error_of(line_with("h", "0644", "0", hash_a, "-", "usr/a")) ==
          ErrorCode::ManifestInvalidField); // hardlinks are reserved (D24)
    CHECK(error_of(line_with("f", "644", "0", hash_a, "-", "usr/a")) ==
          ErrorCode::ManifestInvalidField);
    CHECK(error_of(line_with("f", "0648", "0", hash_a, "-", "usr/a")) ==
          ErrorCode::ManifestInvalidField);
    CHECK(error_of(line_with("f", "0644", "0", "ABC", "-", "usr/a")) ==
          ErrorCode::ManifestInvalidField);
    CHECK(error_of(line_with("f", "0644", "x", hash_a, "-", "usr/a")) ==
          ErrorCode::ManifestInvalidField);
    CHECK(error_of(line_with("f", "0644", "0", hash_a, "-", "/usr/a")) ==
          ErrorCode::ManifestInvalidField);
}

TEST_CASE("type-specific rules are enforced", "[package]") {
    // Directories and symlinks have size 0 and no capabilities.
    CHECK(error_of(line_with("d", "0755", "1", "-", "-", "usr/a")) ==
          ErrorCode::ManifestInvalidField);
    CHECK(error_of(line_with("l", "0777", "0", "target", "cap_chown+ep", "usr/a")) ==
          ErrorCode::ManifestInvalidField);
    // Symlinks have mode 0777 and a target; directories have "-" as content.
    CHECK(error_of(line_with("l", "0755", "0", "target", "-", "usr/a")) ==
          ErrorCode::ManifestInvalidField);
    CHECK(error_of(line_with("d", "0755", "0", "target", "-", "usr/a")) ==
          ErrorCode::ManifestInvalidField);
}

TEST_CASE("owners are names, not numbers", "[package]") {
    CHECK(error_of("d\t0755\t0\troot\t0\t-\t-\tusr\n") == ErrorCode::ManifestInvalidField);
    const auto entries = parse_manifest(example);
    REQUIRE(entries);
    CHECK(entries->front().owner == "root");
}

TEST_CASE("errors name the line and the field", "[package]") {
    const auto entries = parse_manifest(line_with("f", "644", "0", hash_a, "-", "usr/a"));
    REQUIRE_FALSE(entries);
    CHECK(entries.error().params() == std::vector<std::string>{"2", "mode"});
}

TEST_CASE("paths must be in strictly increasing byte order", "[package]") {
    CHECK(error_of("d\t0755\troot\troot\t0\t-\t-\tusr\n"
                   "d\t0755\troot\troot\t0\t-\t-\tetc\n") == ErrorCode::ManifestOutOfOrder);
    CHECK(error_of("d\t0755\troot\troot\t0\t-\t-\tusr\n"
                   "d\t0755\troot\troot\t0\t-\t-\tusr\n") == ErrorCode::ManifestOutOfOrder);
}

TEST_CASE("every parent directory must be listed", "[package]") {
    CHECK(error_of("d\t0755\troot\troot\t0\t-\t-\tusr/lib\n") == ErrorCode::ManifestMissingParent);
    // A file with the parent's name does not count as the parent.
    CHECK(error_of("f\t0644\troot\troot\t0\t" + hash_a +
                   "\t-\tusr\n"
                   "f\t0644\troot\troot\t0\t" +
                   hash_a + "\t-\tusr/a\n") == ErrorCode::ManifestMissingParent);
}
