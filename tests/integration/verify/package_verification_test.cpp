// SPDX-License-Identifier: GPL-3.0-or-later
#include "verify/package_verification.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>

#include "test_root.hpp"

using kpb::core::ErrorCode;
using kpb::core::WarningCode;
using kpb::tests::directory_entry;
using kpb::tests::file_entry;
using kpb::tests::symlink_entry;
using kpb::tests::TestPackage;
using kpb::tests::TestRoot;
using kpb::verify::FindingKind;
using kpb::verify::verify_packages;

namespace {

/// usr/bin/tool, usr/bin/link -> tool and etc/tool.conf as a backup file.
TestPackage tool_package() {
    TestPackage package;
    package.name = "tool";
    package.info_lines = {"backup = etc/tool.conf"};
    package.payload = {directory_entry("etc"),
                       file_entry("etc/tool.conf", "setting=1\n"),
                       directory_entry("usr"),
                       directory_entry("usr/bin"),
                       file_entry("usr/bin/tool", "binary", 0755),
                       symlink_entry("usr/bin/link", "tool")};
    return package;
}

/// The codes found, with their kind, in report order.
std::vector<std::pair<WarningCode, FindingKind>> found(const TestRoot& root) {
    const auto report = verify_packages({.root = root.path(), .names = {}});
    REQUIRE(report);
    std::vector<std::pair<WarningCode, FindingKind>> codes;
    for (const auto& finding : report->findings) {
        codes.emplace_back(finding.detail.code(), finding.kind);
    }
    return codes;
}

} // namespace

TEST_CASE("a package as installed has no findings (D161, D162)", "[integration]") {
    const TestRoot root;
    root.install({root.package(tool_package())});
    const auto report = verify_packages({.root = root.path(), .names = {}});
    REQUIRE(report);
    CHECK(report->packages == 1);
    CHECK(report->paths == 6);
    CHECK(report->findings.empty());
}

TEST_CASE("changes on disk are divergences (D162)", "[integration]") {
    const TestRoot root;
    root.install({root.package(tool_package())});
    root.write("usr/bin/tool", "BINARY"); // same size, other contents
    ::chmod((root.path() / "usr/bin/tool").c_str(), 0700);
    std::filesystem::remove(root.path() / "usr/bin/link");
    std::filesystem::create_symlink("elsewhere", root.path() / "usr/bin/link");
    ::chmod((root.path() / "usr").c_str(), 0700);

    using enum WarningCode;
    CHECK(found(root) == std::vector<std::pair<WarningCode, FindingKind>>{
                             {VerifyModeDiffers, FindingKind::Divergence},       // usr
                             {VerifyLinkTargetDiffers, FindingKind::Divergence}, // usr/bin/link
                             {VerifyModeDiffers, FindingKind::Divergence},       // usr/bin/tool
                             {VerifyContentDiffers, FindingKind::Divergence},
                         });
}

TEST_CASE("missing paths and wrong types are divergences (D162)", "[integration]") {
    const TestRoot root;
    root.install({root.package(tool_package())});
    std::filesystem::remove(root.path() / "usr/bin/tool");
    std::filesystem::create_directory(root.path() / "usr/bin/tool");
    std::filesystem::remove(root.path() / "usr/bin/link");

    using enum WarningCode;
    CHECK(found(root) == std::vector<std::pair<WarningCode, FindingKind>>{
                             {VerifyMissing, FindingKind::Divergence},
                             {VerifyTypeDiffers, FindingKind::Divergence},
                         });
}

TEST_CASE("an edited backup file is only a note (D163)", "[integration]") {
    const TestRoot root;
    root.install({root.package(tool_package())});
    root.write("etc/tool.conf", "setting=2 # edited\n");
    CHECK(found(root) == std::vector<std::pair<WarningCode, FindingKind>>{
                             {WarningCode::VerifyBackupModified, FindingKind::Note}});
}

TEST_CASE("an owner whose name now has another ID is reported once (D164)", "[integration]") {
    const TestRoot root;
    root.install({root.package(tool_package())});
    root.write("etc/passwd", "root:x:5:0::/root:/bin/sh\n");
    const auto report = verify_packages({.root = root.path(), .names = {"tool"}});
    REQUIRE(report);
    const auto moved = std::ranges::count_if(report->findings, [](const auto& finding) {
        return finding.detail.code() == WarningCode::VerifyUserMoved;
    });
    CHECK(moved == 1);
}

TEST_CASE("a name that is not installed is an error (D161)", "[integration]") {
    const TestRoot root;
    root.install({root.package(tool_package())});
    CHECK(verify_packages({.root = root.path(), .names = {"ghost"}}).error().code() ==
          ErrorCode::PackageNotFound);
}
