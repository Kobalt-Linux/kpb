// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/post_processing.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>
#include <sys/xattr.h>

#include "elf_builder.hpp"
#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::core::WarningCode;
using kpb::package::EntryType;
using kpb::package::ManifestEntry;
using kpb::package::PackageOptions;
using kpb::package::PathAttributes;
using kpb::package::post_process;
using kpb::package::PostProcessingRequest;
using kpb::package::PostProcessingResult;

namespace {

/// A build directory with an empty package root inside it.
struct BuildArea {
    kpb::tests::TemporaryDirectory directory;
    std::filesystem::path build = directory.path();
    std::filesystem::path root = directory.path() / "pkg";

    BuildArea() { std::filesystem::create_directories(root); }

    void write(const std::string& path, const std::string& contents, mode_t mode = 0644) const {
        std::filesystem::create_directories((root / path).parent_path());
        std::ofstream(root / path, std::ios::binary) << contents;
        ::chmod((root / path).c_str(), mode);
    }
};

PathAttributes attributes_for(std::string path) {
    PathAttributes attributes;
    attributes.path = std::move(path);
    return attributes;
}

/// Options with stripping off: these tests use hand-made ELF files.
PackageOptions without_strip() {
    PackageOptions options;
    options.strip = false;
    return options;
}

kpb::core::Expected<PostProcessingResult> run(const BuildArea& area,
                                              std::span<const PathAttributes> attributes = {},
                                              std::span<const std::string> backups = {},
                                              bool any = false,
                                              PackageOptions options = without_strip()) {
    return post_process(PostProcessingRequest{.package_root = area.root,
                                              .build_directory = area.build,
                                              .attributes = attributes,
                                              .backups = backups,
                                              .architecture_independent = any,
                                              .options = options});
}

ManifestEntry entry_named(const PostProcessingResult& result, const std::string& path) {
    const auto found = std::ranges::find(result.manifest, path, &ManifestEntry::path);
    if (found == result.manifest.end()) {
        throw std::runtime_error("no entry " + path);
    }
    return *found;
}

ErrorCode error_of(const kpb::core::Expected<PostProcessingResult>& result) {
    REQUIRE_FALSE(result);
    return result.error().code();
}

bool has_warning(const PostProcessingResult& result, WarningCode code) {
    return std::ranges::any_of(result.warnings,
                               [code](const kpb::core::Warning& w) { return w.code() == code; });
}

} // namespace

TEST_CASE("by default everything is root:root without special bits", "[package]") {
    const BuildArea area;
    area.write("usr/bin/tool", "x", 01755);
    const auto result = run(area);
    REQUIRE(result);
    const auto& tool = entry_named(*result, "usr/bin/tool");
    CHECK(tool.owner == "root");
    CHECK(tool.mode == 0755); // the sticky bit is dropped silently
}

TEST_CASE("undeclared setuid and setgid are refused (D16)", "[package]") {
    const BuildArea area;
    area.write("usr/bin/su", "x", 04755);
    CHECK(error_of(run(area)) == ErrorCode::PackageUndeclaredPrivilege);

    const BuildArea other;
    other.write("usr/bin/wall", "x", 02755);
    CHECK(error_of(run(other)) == ErrorCode::PackageUndeclaredPrivilege);
}

TEST_CASE("declared attributes are applied as written", "[package]") {
    const BuildArea area;
    area.write("usr/bin/sudo", "x", 04755);
    area.write("usr/bin/ping", "x", 0755);
    std::filesystem::create_directories(area.root / "var" / "lib" / "postgres");

    PathAttributes sudo = attributes_for("usr/bin/sudo");
    sudo.mode = 04755;
    PathAttributes ping = attributes_for("usr/bin/ping");
    ping.caps = "cap_net_raw+ep";
    PathAttributes postgres = attributes_for("var/lib/postgres");
    postgres.owner = "postgres";
    postgres.group = "postgres";
    postgres.mode = 0700;
    const std::vector<PathAttributes> attributes = {sudo, ping, postgres};

    const auto result = run(area, attributes);
    REQUIRE(result);
    CHECK(entry_named(*result, "usr/bin/sudo").mode == 04755);
    CHECK(entry_named(*result, "usr/bin/ping").caps == "cap_net_raw+ep");
    const auto& directory = entry_named(*result, "var/lib/postgres");
    CHECK(directory.owner == "postgres");
    CHECK(directory.mode == 0700);
}

TEST_CASE("a privileged file must be in directories only root can change (D205)", "[package]") {
    const BuildArea area;
    area.write("srv/app/helper", "x", 04755);
    PathAttributes helper = attributes_for("srv/app/helper");
    helper.mode = 04755;
    PathAttributes app = attributes_for("srv/app");
    app.owner = "svc";
    app.group = "svc";
    const std::vector<PathAttributes> attributes = {helper, app};
    const auto refused = run(area, attributes);
    CHECK(error_of(refused) == ErrorCode::PackagePrivilegedFileUnsafe);

    // Capabilities count as privileges, and a directory writable by its group
    // is not only root's either.
    const BuildArea other;
    other.write("opt/tools/ping", "x", 0755);
    PathAttributes ping = attributes_for("opt/tools/ping");
    ping.caps = "cap_net_raw+ep";
    PathAttributes tools = attributes_for("opt/tools");
    tools.mode = 0775;
    const std::vector<PathAttributes> group_writable = {ping, tools};
    CHECK(error_of(run(other, group_writable)) == ErrorCode::PackagePrivilegedFileUnsafe);
}

TEST_CASE("a setgid directory of another owner is not a privileged file (D205)", "[package]") {
    const BuildArea area;
    std::filesystem::create_directories(area.root / "var" / "mail");
    PathAttributes mail = attributes_for("var/mail");
    mail.group = "mail";
    mail.mode = 02775;
    const std::vector<PathAttributes> attributes = {mail};
    CHECK(run(area, attributes));
}

TEST_CASE("attrs must point at existing paths with valid values", "[package]") {
    const BuildArea area;
    area.write("usr/bin/tool", "x");
    std::filesystem::create_symlink("tool", area.root / "usr" / "bin" / "link");

    const std::vector<PathAttributes> missing = {attributes_for("usr/bin/nothing")};
    CHECK(error_of(run(area, missing)) == ErrorCode::PackageAttributesPathMissing);

    PathAttributes bad_owner = attributes_for("usr/bin/tool");
    bad_owner.owner = "Root";
    CHECK(error_of(run(area, std::vector{bad_owner})) == ErrorCode::PackageInvalidAttributes);

    PathAttributes caps_on_directory = attributes_for("usr/bin");
    caps_on_directory.caps = "cap_net_raw+ep";
    CHECK(error_of(run(area, std::vector{caps_on_directory})) ==
          ErrorCode::PackageInvalidAttributes);

    PathAttributes mode_on_symlink = attributes_for("usr/bin/link");
    mode_on_symlink.mode = 0755;
    CHECK(error_of(run(area, std::vector{mode_on_symlink})) == ErrorCode::PackageInvalidAttributes);

    const std::vector<PathAttributes> twice = {attributes_for("usr/bin/tool"),
                                               attributes_for("usr/bin/tool")};
    CHECK(error_of(run(area, twice)) == ErrorCode::PackageInvalidAttributes);
}

TEST_CASE("forbidden directories may exist but stay empty (D88)", "[package]") {
    const BuildArea area;
    std::filesystem::create_directories(area.root / "tmp");
    std::filesystem::create_directories(area.root / "usr" / "local");
    PathAttributes tmp = attributes_for("tmp");
    tmp.mode = 01777;
    const auto result = run(area, std::vector{tmp});
    REQUIRE(result);
    CHECK(entry_named(*result, "tmp").mode == 01777);

    area.write("usr/local/bin/tool", "x");
    CHECK(error_of(run(area)) == ErrorCode::PackageForbiddenPath);
}

TEST_CASE("backups must be regular files of the package", "[package]") {
    const BuildArea area;
    area.write("etc/tool.conf", "x");
    CHECK(run(area, {}, std::vector<std::string>{"etc/tool.conf"}));
    CHECK(error_of(run(area, {}, std::vector<std::string>{"etc/missing.conf"})) ==
          ErrorCode::PackageInvalidBackup);
    CHECK(error_of(run(area, {}, std::vector<std::string>{"etc"})) ==
          ErrorCode::PackageInvalidBackup);
}

TEST_CASE("so: dependencies come from the ELF files (D37)", "[package]") {
    const BuildArea area;
    area.write("usr/lib/libfoo.so.1",
               kpb::tests::build_elf(kpb::tests::shared_library("libfoo.so.1", {"libc.so.6"})));
    area.write("usr/bin/foo",
               kpb::tests::build_elf(kpb::tests::pie_executable({"libfoo.so.1", "libbar.so.2"})),
               0755);

    const auto result = run(area);
    REQUIRE(result);
    CHECK(result->library_provides == std::vector<std::string>{"so:libfoo.so.1"});
    CHECK(result->library_depends == std::vector<std::string>{"so:libbar.so.2", "so:libc.so.6"});

    PackageOptions no_autodeps = without_strip();
    no_autodeps.autodeps = false;
    const auto without = run(area, {}, {}, false, no_autodeps);
    REQUIRE(without);
    CHECK(without->library_provides.empty());
    CHECK(without->library_depends.empty());
}

TEST_CASE("an architecture-independent package cannot carry ELF (D50)", "[package]") {
    const BuildArea area;
    area.write("usr/bin/foo", kpb::tests::build_elf(kpb::tests::pie_executable({})), 0755);
    CHECK(error_of(run(area, {}, {}, true)) == ErrorCode::PackageElfInArchitectureIndependent);
}

TEST_CASE("hardlinks become relative symlinks with a warning (D24)", "[package]") {
    const BuildArea area;
    area.write("usr/bin/a", "same");
    std::filesystem::create_hard_link(area.root / "usr" / "bin" / "a",
                                      area.root / "usr" / "bin" / "b");

    const auto result = run(area);
    REQUIRE(result);
    const auto& link = entry_named(*result, "usr/bin/b");
    CHECK(link.type == EntryType::Symlink);
    CHECK(link.link_target == "a");
    CHECK(entry_named(*result, "usr/bin/a").type == EntryType::File);
    CHECK(has_warning(*result, WarningCode::HardlinkConverted));
}

TEST_CASE("documentation and shadowed static libraries can be removed (D90)", "[package]") {
    const BuildArea area;
    area.write("usr/share/doc/foo/README", "x");
    area.write("usr/lib/libfoo.a", "!<arch>\n");
    area.write("usr/lib/libfoo.so", "x");
    area.write("usr/lib/libonly.a", "!<arch>\n");

    PackageOptions options = without_strip();
    options.docs = false;
    options.staticlibs = false;
    const auto result = run(area, {}, {}, false, options);
    REQUIRE(result);

    const auto has = [&](const std::string& path) {
        return std::ranges::find(result->manifest, path, &ManifestEntry::path) !=
               result->manifest.end();
    };
    CHECK_FALSE(has("usr/share/doc"));
    CHECK_FALSE(has("usr/lib/libfoo.a"));
    CHECK(has("usr/lib/libfoo.so"));
    CHECK(has("usr/lib/libonly.a"));
}

TEST_CASE("files that embed the build directory are reported", "[package]") {
    const BuildArea area;
    area.write("usr/lib/pkgconfig/foo.pc", "prefix=" + area.build.string() + "/pkg/usr\n");
    area.write("usr/lib/clean.pc", "prefix=/usr\n");
    const auto result = run(area);
    REQUIRE(result);
    REQUIRE(result->warnings.size() == 1);
    CHECK(result->warnings.front().code() == WarningCode::BuildDirectoryReference);
    CHECK(result->warnings.front().params().front() == "usr/lib/pkgconfig/foo.pc");
}

TEST_CASE("undeclared extended attributes are dropped with a warning (D26)", "[package]") {
    const BuildArea area;
    area.write("usr/share/data", "x");
    if (::setxattr((area.root / "usr" / "share" / "data").c_str(), "user.origin", "x", 1, 0) != 0) {
        SKIP("the temporary file system does not support user extended attributes");
    }
    const auto result = run(area);
    REQUIRE(result);
    CHECK(has_warning(*result, WarningCode::ExtendedAttributeDiscarded));
}

TEST_CASE("a real executable is stripped", "[package]") {
    const BuildArea area;
    std::filesystem::create_directories(area.root / "usr" / "bin");
    std::filesystem::copy_file("/proc/self/exe", area.root / "usr" / "bin" / "copy");
    const auto size_before = std::filesystem::file_size(area.root / "usr" / "bin" / "copy");

    // Every step runs, autodeps included: on some systems (NixOS, for one) a
    // binary names libraries by path, which only produces warnings (D92).
    const auto result = run(area, {}, {}, false, PackageOptions{});
    REQUIRE(result);
    CHECK(entry_named(*result, "usr/bin/copy").size <= size_before);
}

TEST_CASE("a NEEDED that is a path is left out with a warning (D92)", "[package]") {
    const BuildArea area;
    area.write("usr/bin/foo",
               kpb::tests::build_elf(kpb::tests::pie_executable({"libc.so.6", "/opt/lib/libx.so"})),
               0755);
    const auto result = run(area);
    REQUIRE(result);
    CHECK(result->library_depends == std::vector<std::string>{"so:libc.so.6"});
    REQUIRE(result->warnings.size() == 1);
    CHECK(result->warnings.front().code() == WarningCode::FixedPathLibrary);
    CHECK(result->warnings.front().params() ==
          std::vector<std::string>{"usr/bin/foo", "/opt/lib/libx.so"});
}

TEST_CASE("a soname outside the name rules stops the build (D95)", "[package]") {
    const BuildArea area;
    area.write("usr/lib/libodd.so",
               kpb::tests::build_elf(kpb::tests::shared_library("lib odd.so", {})));
    CHECK(error_of(run(area)) == ErrorCode::PackageInvalidSoname);
}
