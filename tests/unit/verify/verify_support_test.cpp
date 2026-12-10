// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdint>
#include <fstream>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "accounts/account_names.hpp"
#include "package/capability_xattr.hpp"
#include "temporary_directory.hpp"
#include "test_etc.hpp"

using kpb::accounts::AccountNames;

TEST_CASE("account names come from passwd and group only (D164)", "[verify]") {
    const kpb::tests::TestEtc etc;
    std::ofstream(etc.path() / "passwd") << "daemon:x:120:120::/:/bin/false\nbad line\n";
    std::ofstream(etc.path() / "group") << "daemon:x:121:\n";
    std::ofstream(etc.path() / "shadow") << "unreadable for others in real life\n";
    const auto names = AccountNames::load(etc.root());
    REQUIRE(names);
    CHECK(names->uid_of("daemon") == 120U);
    CHECK(names->gid_of("daemon") == 121U);
    CHECK(names->uid_of("root") == 0U); // D31
    CHECK_FALSE(names->uid_of("nobody"));
}

TEST_CASE("capabilities compare the same in revisions 2 and 3", "[verify]") {
    const auto expected = kpb::package::capability_xattr_from_text("cap_net_raw+ep");
    REQUIRE(expected);
    std::vector<std::uint8_t> revision_3 = *expected;
    revision_3[3] = 0x03;                                          // magic: revision 3
    revision_3.insert(revision_3.end(), {0x00, 0x00, 0x01, 0x00}); // root UID 65536
    CHECK(kpb::package::same_capabilities(*expected, revision_3));

    const auto other = kpb::package::capability_xattr_from_text("cap_net_admin+ep");
    REQUIRE(other);
    CHECK_FALSE(kpb::package::same_capabilities(*expected, *other));
    CHECK_FALSE(kpb::package::same_capabilities(*expected, std::vector<std::uint8_t>{1, 2}));
}
