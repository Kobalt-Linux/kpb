// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/recipe_reader.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::recipe::read_recipe;

namespace {

constexpr std::string_view dump_program = KPB_SOURCE_LIBEXEC_DIR "/kpbuild-dump";

/// A recipe directory holding the given KPBUILD.
class ReaderTest {
public:
    explicit ReaderTest(const std::string& kpbuild) {
        std::ofstream(directory_.path() / "KPBUILD") << kpbuild;
    }

    [[nodiscard]] auto read() const {
        const std::array<std::string, 2> environment = {"PATH=/usr/bin", "CARCH=x86_64"};
        const std::filesystem::path program = dump_program;
        return read_recipe({.recipe_directory = directory_.path(),
                            .dump_program = program,
                            .environment = environment,
                            .machine = "x86_64",
                            .output_copy = std::nullopt});
    }

private:
    kpb::tests::TemporaryDirectory directory_;
};

} // namespace

TEST_CASE("the KPBUILD is read through bash (D119, D120)", "[recipe]") {
    const ReaderTest test(R"(
pkgname=zlib
pkgver=1.3.1
pkgrel=1
pkgdesc="Compression library for $CARCH"
license=('Zlib')
arch=("$CARCH")
depends=()
makedepends=(cmake "pkg-config")
echo "printed by the recipe"
build() { :; }
package() { :; }
)");
    const auto recipe = test.read();
    REQUIRE(recipe);
    CHECK(recipe->pkgname == "zlib");
    CHECK(recipe->pkgdesc == "Compression library for x86_64");
    CHECK(recipe->arch == "x86_64");
    CHECK(recipe->depends.empty());
    CHECK(recipe->makedepends.size() == 2);
    CHECK(recipe->functions.build);
    CHECK_FALSE(recipe->functions.check);
}

TEST_CASE("the KPBUILD cannot spoil the dump", "[recipe]") {
    const ReaderTest test(R"(
pkgname=zlib
pkgver=1.3.1
pkgrel=1
pkgdesc=x
license=(Zlib)
arch=(any)
kpbuild_dump_emit() { :; }
package() { :; }
)");
    const auto recipe = test.read();
    REQUIRE(recipe);
    CHECK(recipe->pkgname == "zlib");
}

TEST_CASE("a KPBUILD that bash cannot source is reported", "[recipe]") {
    const ReaderTest broken("pkgname=zlib\nfoo(\n");
    CHECK(broken.read().error().code() == ErrorCode::RecipeSourceFailed);

    const ReaderTest failing("pkgname=zlib\nfalse\n");
    CHECK(failing.read().error().code() == ErrorCode::RecipeSourceFailed);
}

TEST_CASE("the checks of the validation apply to what bash read", "[recipe]") {
    const ReaderTest test("pkgname=zlib\npkgver=1.3.1\npkgrel=1\npkgdesc=x\nlicense=(Zlib)\n"
                          "arch=(any)\n");
    CHECK(test.read().error().code() == ErrorCode::RecipeMissingPackageFunction);
}
