// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/tree_removal.hpp"

#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::fs::remove_tree;

TEST_CASE("a tree is removed without following its symlinks (D196)", "[fs]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::filesystem::path outside = directory.path() / "outside";
    std::filesystem::create_directories(outside);
    std::ofstream(outside / "keep") << "keep";

    const std::filesystem::path tree = directory.path() / "tree";
    std::filesystem::create_directories(tree / "a/b");
    std::ofstream(tree / "a/b/file") << "x";
    std::filesystem::create_directory_symlink(outside, tree / "a/link");

    CHECK_FALSE(remove_tree(tree));
    CHECK_FALSE(std::filesystem::exists(tree));
    CHECK(std::filesystem::exists(outside / "keep"));
}

TEST_CASE("a single file or a missing path can be removed", "[fs]") {
    const kpb::tests::TemporaryDirectory directory;
    std::ofstream(directory.path() / "file") << "x";
    CHECK_FALSE(remove_tree(directory.path() / "file"));
    CHECK_FALSE(std::filesystem::exists(directory.path() / "file"));
    CHECK_FALSE(remove_tree(directory.path() / "missing"));
}

TEST_CASE("a symlink given as the tree is removed, not followed", "[fs]") {
    const kpb::tests::TemporaryDirectory directory;
    std::filesystem::create_directories(directory.path() / "target");
    std::ofstream(directory.path() / "target/keep") << "keep";
    std::filesystem::create_directory_symlink(directory.path() / "target",
                                              directory.path() / "link");
    CHECK_FALSE(remove_tree(directory.path() / "link"));
    CHECK_FALSE(
        std::filesystem::exists(std::filesystem::symlink_status(directory.path() / "link")));
    CHECK(std::filesystem::exists(directory.path() / "target/keep"));
}
