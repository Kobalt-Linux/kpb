// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/extended_attributes.hpp"

#include <algorithm>
#include <fstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <sys/xattr.h>

#include "temporary_directory.hpp"

using kpb::fs::list_extended_attributes;

TEST_CASE("a file without extended attributes has none", "[fs]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "plain";
    std::ofstream(file) << "x";
    const auto names = list_extended_attributes(file);
    REQUIRE(names);
    CHECK(std::ranges::none_of(*names,
                               [](const std::string& name) { return name.starts_with("user."); }));
}

TEST_CASE("extended attributes are listed by name", "[fs]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = directory.path() / "tagged";
    std::ofstream(file) << "x";
    if (::setxattr(file.c_str(), "user.kpb.test", "1", 1, 0) != 0) {
        SKIP("the temporary file system does not support user extended attributes");
    }
    const auto names = list_extended_attributes(file);
    REQUIRE(names);
    CHECK(std::ranges::find(*names, "user.kpb.test") != names->end());
}
