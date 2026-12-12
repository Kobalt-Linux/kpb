// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/staged_changes.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>

#include "fs/root_directory.hpp"
#include "temporary_directory.hpp"

using kpb::transaction::StagedChanges;

namespace {

void write(const std::filesystem::path& file, const std::string& text) {
    std::ofstream(file) << text;
}

/// Records a staged file as the stager does, with the directory that holds it.
void stage(StagedChanges& changes, const kpb::fs::RootDirectory& root, const std::string& path) {
    auto parent = root.open_parent(path, kpb::fs::Resolution::NoSymlinks);
    REQUIRE(parent);
    changes.add_staged_file(path, *parent);
}

ino_t inode_of(const std::filesystem::path& file) {
    struct stat status{};
    REQUIRE(::stat(file.c_str(), &status) == 0);
    return status.st_ino;
}

bool is_setuid(const std::filesystem::path& file) {
    return (std::filesystem::status(file).permissions() & std::filesystem::perms::set_uid) !=
           std::filesystem::perms::none;
}

} // namespace

TEST_CASE("commit renames the staged files to their final paths (D111)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    const auto final_path = root.path() / "file";
    const auto temporary = root.path() / "file.kpb-tmp";
    write(final_path, "old");
    write(temporary, "new");

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "file");
    REQUIRE(changes.commit());
    CHECK_FALSE(std::filesystem::exists(temporary));
    CHECK(std::filesystem::file_size(final_path) == 3);
}

TEST_CASE("discarding removes staged files and created directories (D111)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    const auto directory = root.path() / "usr";
    const auto nested = directory / "bin";
    std::filesystem::create_directories(nested);
    write(nested / "tool.kpb-tmp", "partial");
    write(root.path() / "kept", "untouched");

    {
        const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
        StagedChanges changes(opened);
        changes.add_created_directory("usr");
        changes.add_created_directory("usr/bin");
        stage(changes, opened, "usr/bin/tool");
        // Destroyed without commit(): discarded.
    }
    CHECK_FALSE(std::filesystem::exists(directory));
    CHECK(std::filesystem::exists(root.path() / "kept"));
}

TEST_CASE("a failed rename deletes the rest of the staged files", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    write(root.path() / "b.kpb-tmp", "b");

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "a"); // never written
    stage(changes, opened, "b");
    const auto committed = changes.commit();
    REQUIRE_FALSE(committed);
    CHECK(committed.error().code() == kpb::core::ErrorCode::FileRenameFailed);
    CHECK_FALSE(std::filesystem::exists(root.path() / "b.kpb-tmp"));
}

TEST_CASE("a directory swapped for a symlink stops every rename (D110, D181, D200)",
          "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    const kpb::tests::TemporaryDirectory elsewhere;
    std::filesystem::create_directories(root.path() / "etc/app");
    write(root.path() / "etc/app/app.conf.kpb-tmp", "new");
    write(elsewhere.path() / "app.conf.kpb-tmp", "planted");

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "etc/app/app.conf");
    // Between staging and renaming, the directory becomes a symlink elsewhere.
    std::filesystem::remove_all(root.path() / "etc/app");
    std::filesystem::create_directory_symlink(elsewhere.path(), root.path() / "etc/app");

    const auto committed = changes.commit();
    REQUIRE_FALSE(committed);
    CHECK(committed.error().code() == kpb::core::ErrorCode::PathChangedDuringTransaction);
    CHECK_FALSE(std::filesystem::exists(elsewhere.path() / "app.conf"));
    CHECK(std::filesystem::exists(elsewhere.path() / "app.conf.kpb-tmp"));
}

TEST_CASE("a moved directory stops the transaction before any rename (D200)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    std::filesystem::create_directories(root.path() / "opt/app");
    std::filesystem::create_directories(root.path() / "srv/svc/data");
    write(root.path() / "opt/app/aaa", "v1");
    write(root.path() / "opt/app/aaa.kpb-tmp", "v3");
    write(root.path() / "srv/svc/data/svc.conf.kpb-tmp", "v3");

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    changes.add_created_directory("usr");
    std::filesystem::create_directories(root.path() / "usr");
    stage(changes, opened, "opt/app/aaa");
    stage(changes, opened, "srv/svc/data/svc.conf");
    // The owner of srv/svc moves the directory away and puts another in its place.
    std::filesystem::rename(root.path() / "srv/svc/data", root.path() / "srv/svc/data.old");
    std::filesystem::create_directory(root.path() / "srv/svc/data");

    const auto committed = changes.commit();
    REQUIRE_FALSE(committed);
    CHECK(committed.error().code() == kpb::core::ErrorCode::PathChangedDuringTransaction);
    CHECK(committed.error().params().front() == "srv/svc/data");
    // Nothing was renamed, and what the transaction made is gone.
    std::ifstream stream(root.path() / "opt/app/aaa");
    std::string contents;
    stream >> contents;
    CHECK(contents == "v1");
    CHECK_FALSE(std::filesystem::exists(root.path() / "opt/app/aaa.kpb-tmp"));
    CHECK_FALSE(std::filesystem::exists(root.path() / "usr"));
}

TEST_CASE("setuid is applied only when the files are renamed (D200)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    const auto temporary = root.path() / "tool.kpb-tmp";
    write(temporary, "binary");
    std::filesystem::permissions(temporary, std::filesystem::perms(0755));

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "tool");
    changes.defer_privileges("tool",
                             {.mode = 04755, .capabilities = {}, .inode = inode_of(temporary)});
    CHECK_FALSE(is_setuid(temporary));
    REQUIRE(changes.commit());
    CHECK(is_setuid(root.path() / "tool"));
}

TEST_CASE("a file left in a moved directory never gets its setuid (D200)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    std::filesystem::create_directories(root.path() / "srv/data");
    const auto temporary = root.path() / "srv/data/tool.kpb-tmp";
    write(temporary, "binary");
    std::filesystem::permissions(temporary, std::filesystem::perms(0755));

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "srv/data/tool");
    changes.defer_privileges("srv/data/tool",
                             {.mode = 04755, .capabilities = {}, .inode = inode_of(temporary)});
    std::filesystem::rename(root.path() / "srv/data", root.path() / "srv/moved");

    REQUIRE_FALSE(changes.commit());
    REQUIRE(std::filesystem::exists(root.path() / "srv/moved/tool.kpb-tmp"));
    CHECK_FALSE(is_setuid(root.path() / "srv/moved/tool.kpb-tmp"));
}

TEST_CASE("a directory moved during the renames keeps no privileged file (D200)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    std::filesystem::create_directories(root.path() / "opt");
    std::filesystem::create_directories(root.path() / "srv/data");
    write(root.path() / "opt/aaa.kpb-tmp", "v4");
    const auto temporary = root.path() / "srv/data/tool.kpb-tmp";
    write(temporary, "binary");
    std::filesystem::permissions(temporary, std::filesystem::perms(0755));

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "opt/aaa");
    stage(changes, opened, "srv/data/tool");
    changes.defer_privileges("srv/data/tool",
                             {.mode = 04755, .capabilities = {}, .inode = inode_of(temporary)});
    // After every check passed and the file got its setuid, the owner of srv
    // moves data away and puts a symlink in its place.
    changes.on_each_rename([&](const std::string& file) {
        if (file == "srv/data/tool") {
            std::filesystem::rename(root.path() / "srv/data", root.path() / "srv/moved");
            std::filesystem::create_directory_symlink("moved", root.path() / "srv/data");
        }
    });

    REQUIRE_FALSE(changes.commit());
    CHECK(std::filesystem::exists(root.path() / "opt/aaa")); // accepted: D111, D200
    CHECK_FALSE(std::filesystem::exists(root.path() / "srv/moved/tool.kpb-tmp"));
    CHECK_FALSE(std::filesystem::exists(root.path() / "srv/moved/tool"));
}

TEST_CASE("a directory moved right after the check is caught after the rename (D200)",
          "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    std::filesystem::create_directories(root.path() / "srv/data");
    const auto temporary = root.path() / "srv/data/tool.kpb-tmp";
    write(temporary, "binary");
    std::filesystem::permissions(temporary, std::filesystem::perms(0755));

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "srv/data/tool");
    changes.defer_privileges("srv/data/tool",
                             {.mode = 04755, .capabilities = {}, .inode = inode_of(temporary)});
    // Moved, with a real directory in its place, after the per-file check: the
    // rename lands in the moved directory, and the check after it undoes that.
    changes.on_each_rename([&](const std::string& /*file*/) {
        std::filesystem::rename(root.path() / "srv/data", root.path() / "srv/moved");
        std::filesystem::create_directory(root.path() / "srv/data");
    });

    const auto committed = changes.commit();
    REQUIRE_FALSE(committed);
    CHECK(committed.error().code() == kpb::core::ErrorCode::PathChangedDuringTransaction);
    CHECK_FALSE(std::filesystem::exists(root.path() / "srv/moved/tool.kpb-tmp"));
    CHECK_FALSE(std::filesystem::exists(root.path() / "srv/data/tool"));
}

TEST_CASE("a privileged file whose rename fails is deleted (D200)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    const auto temporary = root.path() / "tool.kpb-tmp";
    write(temporary, "binary");
    std::filesystem::permissions(temporary, std::filesystem::perms(0755));
    // A directory where the file goes: rename() fails with EISDIR.
    std::filesystem::create_directories(root.path() / "tool/inside");

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "tool");
    changes.defer_privileges("tool",
                             {.mode = 04755, .capabilities = {}, .inode = inode_of(temporary)});
    const auto committed = changes.commit();
    REQUIRE_FALSE(committed);
    CHECK(committed.error().code() == kpb::core::ErrorCode::FileRenameFailed);
    CHECK_FALSE(std::filesystem::exists(temporary));
}

TEST_CASE("no privilege is granted under a directory others can change (D206)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    std::filesystem::create_directories(root.path() / "srv/app");
    const auto temporary = root.path() / "srv/app/helper.kpb-tmp";
    write(temporary, "binary");
    std::filesystem::permissions(temporary, std::filesystem::perms(0755));

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    stage(changes, opened, "srv/app/helper");
    changes.defer_privileges("srv/app/helper",
                             {.mode = 04755, .capabilities = {}, .inode = inode_of(temporary)});
    // After the plan, a level above the file became writable by its group.
    std::filesystem::permissions(root.path() / "srv", std::filesystem::perms(0775));

    const auto committed = changes.commit();
    REQUIRE_FALSE(committed);
    CHECK(committed.error().code() == kpb::core::ErrorCode::PackagePrivilegedFileUnsafe);
    CHECK(committed.error().params() == std::vector<std::string>{"srv/app/helper", "srv"});
    CHECK_FALSE(std::filesystem::exists(temporary));
    CHECK_FALSE(std::filesystem::exists(root.path() / "srv/app/helper"));
}
