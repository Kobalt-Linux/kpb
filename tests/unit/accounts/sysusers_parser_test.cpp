// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/sysusers_parser.hpp"

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::accounts::parse_sysusers;
using kpb::accounts::SysusersEntry;
using kpb::accounts::SysusersFile;
using kpb::accounts::SysusersType;
using kpb::core::ErrorCode;
using kpb::core::WarningCode;

namespace {

SysusersFile parse(const std::string& text) {
    return parse_sysusers({.file_name = "test.conf", .text = text}).value();
}

ErrorCode error_of(const std::string& text) {
    const auto parsed = parse_sysusers({.file_name = "test.conf", .text = text});
    REQUIRE_FALSE(parsed);
    return parsed.error().code();
}

} // namespace

TEST_CASE("the specification example is read", "[accounts]") {
    const auto file = parse("g postgres -\n"
                            "u postgres - \"PostgreSQL\" /var/lib/postgres\n");
    REQUIRE(file.entries.size() == 2);

    const SysusersEntry& group = file.entries[0];
    CHECK(group.type == SysusersType::Group);
    CHECK(group.name == "postgres");
    CHECK_FALSE(group.id);

    const SysusersEntry& user = file.entries[1];
    CHECK(user.type == SysusersType::User);
    CHECK(user.gecos == "PostgreSQL");
    CHECK(user.home == "/var/lib/postgres");
    CHECK(user.shell == "/usr/bin/nologin"); // D96
}

TEST_CASE("missing and '-' fields take the D96 defaults", "[accounts]") {
    const auto file = parse("u daemon 6");
    const SysusersEntry& user = file.entries.at(0);
    CHECK(user.id == 6U);
    CHECK(user.gecos.empty());
    CHECK(user.home == "/");
    CHECK(user.shell == "/usr/bin/nologin");
}

TEST_CASE("u accepts N:group", "[accounts]") {
    const auto by_name = parse("u kpb-user 90:kpb-user");
    CHECK(by_name.entries.at(0).id == 90U);
    CHECK(by_name.entries.at(0).primary_group == "kpb-user");

    const auto by_number = parse("u nobody 65534:65534");
    CHECK(by_number.entries.at(0).primary_group == "65534");
}

TEST_CASE("m lines name a user and a group", "[accounts]") {
    const auto file = parse("m bin daemon");
    CHECK(file.entries.at(0).type == SysusersType::Member);
    CHECK(file.entries.at(0).name == "bin");
    CHECK(file.entries.at(0).member_of == "daemon");
}

TEST_CASE("comments and blank lines are skipped", "[accounts]") {
    const auto file = parse("# system accounts\n\n   \n  # indented\ng audio 11\n");
    CHECK(file.entries.size() == 1);
}

TEST_CASE("other line types are skipped with a warning (D96)", "[accounts]") {
    const auto file = parse("r - 500-900\nu! locked -\ng audio 11\n");
    CHECK(file.entries.size() == 1);
    REQUIRE(file.warnings.size() == 2);
    CHECK(file.warnings[0].code() == WarningCode::SysusersUnsupportedLine);
    CHECK(file.warnings[0].params() == std::vector<std::string>{"test.conf", "1", "r"});
}

TEST_CASE("invalid lines and fields are refused", "[accounts]") {
    CHECK(error_of("u") == ErrorCode::SysusersInvalidLine);
    CHECK(error_of("u name - \"unterminated") == ErrorCode::SysusersInvalidLine);
    CHECK(error_of("u Postgres -") == ErrorCode::SysusersInvalidField);
    CHECK(error_of("u postgres /var/lib/postgres") == ErrorCode::SysusersInvalidField);
    CHECK(error_of("u postgres abc") == ErrorCode::SysusersInvalidField);
    CHECK(error_of("u postgres 4294967295") == ErrorCode::SysusersInvalidField);
    CHECK(error_of("g audio 11:audio") == ErrorCode::SysusersInvalidField);
    CHECK(error_of("u postgres - \"a:b\"") == ErrorCode::SysusersInvalidField);
    CHECK(error_of("m bin") == ErrorCode::SysusersInvalidField);
}

TEST_CASE("errors point at the file and the line", "[accounts]") {
    const auto parsed =
        parse_sysusers({.file_name = "postgres.conf", .text = "g postgres -\nu Bad -\n"});
    REQUIRE_FALSE(parsed);
    CHECK(parsed.error().params() == std::vector<std::string>{"postgres.conf", "2", "name"});
}
