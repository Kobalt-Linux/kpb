// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/recipe_copy.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>

#include "temporary_directory.hpp"

using kpb::build::copy_recipe;
using kpb::core::ErrorCode;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

} // namespace

TEST_CASE("the recipe is copied with its files, directories and symlinks (D131)", "[build]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::filesystem::path recipe = directory.path() / "recipe";
    std::filesystem::create_directories(recipe / "patches");
    std::ofstream(recipe / "KPBUILD") << "pkgname=x\n";
    std::ofstream(recipe / "patches/fix.patch") << "patch\n";
    std::filesystem::permissions(recipe / "KPBUILD", std::filesystem::perms(0750));
    std::filesystem::create_symlink("/etc/shadow", recipe / "secret");

    const std::filesystem::path copy = directory.path() / "copy";
    REQUIRE(copy_recipe(recipe, copy));
    CHECK(read(copy / "KPBUILD") == "pkgname=x\n");
    CHECK(read(copy / "patches/fix.patch") == "patch\n");
    CHECK(std::filesystem::status(copy / "KPBUILD").permissions() == std::filesystem::perms(0750));
    // Copied as a symlink, never followed.
    CHECK(std::filesystem::read_symlink(copy / "secret") == "/etc/shadow");
}

TEST_CASE("a FIFO in the recipe is refused without blocking (D131, D194)", "[build]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::filesystem::path recipe = directory.path() / "recipe";
    std::filesystem::create_directories(recipe / "sub");
    std::ofstream(recipe / "KPBUILD") << "pkgname=x\n";
    REQUIRE(::mkfifo((recipe / "sub/pipe").c_str(), 0600) == 0);

    const auto copied = copy_recipe(recipe, directory.path() / "copy");
    REQUIRE_FALSE(copied);
    CHECK(copied.error().code() == ErrorCode::BuildRecipeSpecialFile);
    CHECK(copied.error().params().front() == (recipe / "sub/pipe").string());
}

TEST_CASE("a recipe is never copied into an existing directory", "[build]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::filesystem::path recipe = directory.path() / "recipe";
    std::filesystem::create_directories(recipe);
    std::filesystem::create_directories(directory.path() / "copy");
    CHECK_FALSE(copy_recipe(recipe, directory.path() / "copy"));
}
