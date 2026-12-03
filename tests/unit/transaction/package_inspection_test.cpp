// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/package_inspection.hpp"

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"
#include "test_package.hpp"

using kpb::core::ErrorCode;
using kpb::tests::file_entry;
using kpb::tests::TestPackage;
using kpb::tests::write_test_package;
using kpb::transaction::inspect_package;
using kpb::transaction::is_sysusers_path;
using kpb::transaction::reopen_package;

namespace {

TestPackage package_with_sysusers() {
    TestPackage package;
    package.name = "postgresql";
    package.payload = {kpb::tests::directory_entry("usr"), kpb::tests::directory_entry("usr/lib"),
                       kpb::tests::directory_entry("usr/lib/sysusers.d"),
                       file_entry("usr/lib/sysusers.d/postgresql.conf", "u postgres -\n"),
                       file_entry("usr/lib/README", "text")};
    return package;
}

} // namespace

TEST_CASE("sysusers.d paths are recognized", "[transaction]") {
    CHECK(is_sysusers_path("usr/lib/sysusers.d/x.conf"));
    CHECK_FALSE(is_sysusers_path("usr/lib/sysusers.d/.conf"));
    CHECK_FALSE(is_sysusers_path("usr/lib/sysusers.d/sub/x.conf"));
    CHECK_FALSE(is_sysusers_path("etc/sysusers.d/x.conf"));
    CHECK_FALSE(is_sysusers_path("usr/lib/sysusers.d/x.txt"));
}

TEST_CASE("inspection reads the whole package and keeps sysusers.d files (D105)", "[transaction]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto file = write_test_package(directory.path(), package_with_sysusers());
    const auto inspected = inspect_package(file, "x86_64");
    REQUIRE(inspected);
    REQUIRE(inspected->sysusers.size() == 1);
    CHECK(inspected->sysusers[0].path == "usr/lib/sysusers.d/postgresql.conf");
    CHECK(inspected->sysusers[0].text == "u postgres -\n");
}

TEST_CASE("only 'any' and the machine's architecture are accepted (D104)", "[transaction]") {
    const kpb::tests::TemporaryDirectory directory;
    TestPackage package = package_with_sysusers();
    package.arch = "aarch64";
    const auto file = write_test_package(directory.path(), package);
    CHECK(inspect_package(file, "aarch64"));
    const auto refused = inspect_package(file, "x86_64");
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code() == ErrorCode::PackageArchitectureMismatch);
}

TEST_CASE("a package replaced after inspection is refused (D105)", "[transaction]") {
    const kpb::tests::TemporaryDirectory directory;
    TestPackage package = package_with_sysusers();
    const auto file = write_test_package(directory.path(), package);
    const auto inspected = inspect_package(file, "x86_64").value();
    CHECK(reopen_package(inspected));

    package.payload.push_back(file_entry("usr/lib/OTHER", "changed"));
    write_test_package(directory.path(), package);
    const auto reopened = reopen_package(inspected);
    REQUIRE_FALSE(reopened);
    CHECK(reopened.error().code() == ErrorCode::PackageChangedOnDisk);
}
