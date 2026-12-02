// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/capability_xattr.hpp"

#include <cstdint>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::core::ErrorCode;
using kpb::package::capability_xattr_from_text;

TEST_CASE("capabilities become a revision 2 security.capability value", "[package]") {
    // CAP_NET_RAW is capability 13: bit 13 of the first permitted word.
    const std::vector<std::uint8_t> expected = {
        0x01, 0x00, 0x00, 0x02, // VFS_CAP_REVISION_2 | VFS_CAP_FLAGS_EFFECTIVE
        0x00, 0x20, 0x00, 0x00, // permitted, capabilities 0-31
        0x00, 0x00, 0x00, 0x00, // inheritable, capabilities 0-31
        0x00, 0x00, 0x00, 0x00, // permitted, capabilities 32-63
        0x00, 0x00, 0x00, 0x00, // inheritable, capabilities 32-63
    };
    CHECK(capability_xattr_from_text("cap_net_raw+ep").value() == expected);
}

TEST_CASE("without +e the effective flag stays off", "[package]") {
    const auto value = capability_xattr_from_text("cap_net_raw+p").value();
    CHECK(value.at(0) == 0x00);
    CHECK(value.at(3) == 0x02);
}

TEST_CASE("capabilities above 31 go into the second word", "[package]") {
    // CAP_SYSLOG is capability 34: bit 2 of the second permitted word.
    const auto value = capability_xattr_from_text("cap_syslog+p").value();
    CHECK(value.at(12) == 0x04);
}

TEST_CASE("text that is not cap_from_text notation is refused", "[package]") {
    const auto value = capability_xattr_from_text("cap_not_a_thing+ep");
    REQUIRE_FALSE(value);
    CHECK(value.error().code() == ErrorCode::InvalidCapabilities);
}
