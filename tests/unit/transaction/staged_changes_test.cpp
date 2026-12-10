// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/staged_changes.hpp"

#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>

#include "fs/root_directory.hpp"
#include "temporary_directory.hpp"

using kpb::transaction::StagedChanges;

namespace {

void write(const std::filesystem::path& file, const std::string& text) {
    std::ofstream(file) << text;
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
    changes.add_staged_file("file");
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
        changes.add_staged_file("usr/bin/tool");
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
    changes.add_staged_file("a"); // never written
    changes.add_staged_file("b");
    const auto committed = changes.commit();
    REQUIRE_FALSE(committed);
    CHECK(committed.error().code() == kpb::core::ErrorCode::FileRenameFailed);
    CHECK_FALSE(std::filesystem::exists(root.path() / "b.kpb-tmp"));
}

TEST_CASE("a directory swapped for a symlink stops the rename (D110, D181)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    const kpb::tests::TemporaryDirectory elsewhere;
    std::filesystem::create_directories(root.path() / "etc/app");
    write(root.path() / "etc/app/app.conf.kpb-tmp", "new");
    write(elsewhere.path() / "app.conf.kpb-tmp", "planted");

    const auto opened = kpb::fs::RootDirectory::open(root.path()).value();
    StagedChanges changes(opened);
    changes.add_staged_file("etc/app/app.conf");
    // Between staging and renaming, the directory becomes a symlink elsewhere.
    std::filesystem::remove_all(root.path() / "etc/app");
    std::filesystem::create_directory_symlink(elsewhere.path(), root.path() / "etc/app");

    REQUIRE_FALSE(changes.commit());
    CHECK_FALSE(std::filesystem::exists(elsewhere.path() / "app.conf"));
    CHECK(std::filesystem::exists(elsewhere.path() / "app.conf.kpb-tmp"));
}
