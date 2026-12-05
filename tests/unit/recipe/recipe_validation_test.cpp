// SPDX-License-Identifier: GPL-3.0-or-later
#include <fstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "recipe/recipe_validation.hpp"
#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::recipe::DumpedVariable;
using kpb::recipe::RecipeDump;
using kpb::recipe::validate_recipe;

namespace {

DumpedVariable text(std::string value) {
    return {.is_array = false, .values = {std::move(value)}};
}

DumpedVariable array(std::vector<std::string> values) {
    return {.is_array = true, .values = std::move(values)};
}

/// The smallest valid recipe, which each test changes, in a recipe directory
/// that holds one file, "zlib.install".
class ValidationTest {
public:
    ValidationTest() {
        std::ofstream(directory_.path() / "zlib.install") << "post_install() { :; }\n";
        dump_.variables = {{"pkgname", text("zlib")},
                           {"pkgver", text("1.3.1")},
                           {"pkgrel", text("1")},
                           {"pkgdesc", text("Compression library")},
                           {"license", array({"Zlib"})},
                           {"arch", array({"x86_64", "aarch64"})}};
        dump_.functions = {"package"};
    }

    RecipeDump& dump() noexcept { return dump_; }

    void set(const std::string& name, DumpedVariable value) {
        dump_.variables.insert_or_assign(name, std::move(value));
    }

    [[nodiscard]] auto validate() const {
        return validate_recipe(dump_, {.recipe_directory = directory_.path(), .machine = "x86_64"});
    }

    [[nodiscard]] ErrorCode error() const { return validate().error().code(); }

    [[nodiscard]] std::vector<std::string> error_params() const {
        return validate().error().params();
    }

private:
    kpb::tests::TemporaryDirectory directory_;
    RecipeDump dump_;
};

} // namespace

TEST_CASE("a minimal recipe is valid", "[recipe]") {
    const ValidationTest test;
    const auto recipe = test.validate();
    REQUIRE(recipe);
    CHECK(recipe->pkgname == "zlib");
    CHECK(recipe->version.to_string() == "1.3.1-1");
    CHECK(recipe->arch == "x86_64");
    CHECK(recipe->licenses == std::vector<std::string>{"Zlib"});
    CHECK_FALSE(recipe->functions.prepare);
    CHECK_FALSE(recipe->functions.check);
    CHECK(recipe->sources.empty());
}

TEST_CASE("every field of a full recipe is read", "[recipe]") {
    ValidationTest test;
    test.set("epoch", text("2"));
    test.set("url", text("https://zlib.net"));
    test.set("depends", array({"glibc>=2.40", "so:libc.so.6"}));
    test.set("makedepends", array({"cmake"}));
    test.set("checkdepends", array({"python"}));
    test.set("optdepends", array({"zlib-doc: the manual"}));
    test.set("provides", array({"libz=1.3.1"}));
    test.set("conflicts", array({"zlib-ng<2"}));
    test.set("replaces", array({"zlib1g"}));
    test.set("backup", array({"etc/zlib.conf"}));
    test.set("options", array({"!strip"}));
    test.set("install", text("zlib.install"));
    test.set("attrs", array({"usr/bin/x mode=4755"}));
    test.set("source", array({"https://zlib.net/zlib-1.3.1.tar.xz"}));
    test.set("sha256sums", array({std::string(64, '0')}));
    test.dump().functions = {"prepare", "build", "check", "package"};

    const auto recipe = test.validate();
    REQUIRE(recipe);
    CHECK(recipe->version.to_string() == "2:1.3.1-1");
    CHECK(recipe->url == "https://zlib.net");
    CHECK(recipe->depends.size() == 2);
    CHECK(recipe->makedepends.front().name() == "cmake");
    CHECK(recipe->checkdepends.front().name() == "python");
    CHECK(recipe->optdepends.front().reason == "the manual");
    CHECK(recipe->provides.front().to_string() == "libz=1.3.1");
    CHECK(recipe->conflicts.front().to_string() == "zlib-ng<2");
    CHECK(recipe->replaces.front().name() == "zlib1g");
    CHECK(recipe->backups == std::vector<std::string>{"etc/zlib.conf"});
    CHECK(recipe->options.strip == false);
    CHECK(recipe->install == "zlib.install");
    CHECK(recipe->attributes.front().mode == 04755U);
    CHECK(recipe->sources.front().name == "zlib-1.3.1.tar.xz");
    CHECK(recipe->functions.prepare);
    CHECK(recipe->functions.build);
    CHECK(recipe->functions.check);
}

TEST_CASE("required variables must be present", "[recipe]") {
    for (const std::string name : {"pkgname", "pkgver", "pkgrel", "pkgdesc", "license", "arch"}) {
        ValidationTest test;
        test.dump().variables.erase(name);
        CHECK(test.error() == ErrorCode::RecipeMissingVariable);
        CHECK(test.error_params() == std::vector<std::string>{name});
    }
    ValidationTest test;
    test.set("license", array({}));
    CHECK(test.error() == ErrorCode::RecipeMissingVariable);
}

TEST_CASE("a variable of the wrong type is an error (D121)", "[recipe]") {
    ValidationTest test;
    test.set("pkgdesc", array({"Compression library"}));
    CHECK(test.error() == ErrorCode::RecipeWrongType);
    CHECK(test.error_params() == std::vector<std::string>{"pkgdesc", "string"});

    test.set("pkgdesc", text("Compression library"));
    test.set("depends", text("glibc"));
    CHECK(test.error() == ErrorCode::RecipeWrongType);
    CHECK(test.error_params() == std::vector<std::string>{"depends", "array"});
}

TEST_CASE("invalid values name the variable", "[recipe]") {
    const std::vector<std::pair<std::string, DumpedVariable>> cases = {
        {"pkgname", text("libsigc++")},
        {"pkgver", text("1.3-1")},
        {"pkgrel", text("0")},
        {"pkgrel", text("1.1")},
        {"epoch", text("-1")},
        {"pkgdesc", text("two\nlines")},
        {"url", text("")},
        {"license", array({"GPL 2"})},
        {"depends", array({"glibc>>2"})},
        {"optdepends", array({"zlib-doc"})},
        {"optdepends", array({"zlib-doc>=1: the manual"})},
        {"provides", array({"libz>=1"})},
        {"backup", array({"/etc/zlib.conf"})},
    };
    for (const auto& [name, value] : cases) {
        ValidationTest test;
        test.set(name, value);
        CHECK(test.error() == ErrorCode::RecipeInvalidValue);
        CHECK(test.error_params().front() == name);
    }
}

TEST_CASE("arch is any alone or includes the machine (D122)", "[recipe]") {
    ValidationTest test;
    test.set("arch", array({"any"}));
    CHECK(test.validate()->arch == "any");

    test.set("arch", array({"any", "x86_64"}));
    CHECK(test.error() == ErrorCode::RecipeInvalidValue);

    test.set("arch", array({"aarch64"}));
    CHECK(test.error() == ErrorCode::RecipeArchitectureMismatch);
    CHECK(test.error_params() == std::vector<std::string>{"x86_64"});
}

TEST_CASE("the install file must be in the recipe directory", "[recipe]") {
    ValidationTest test;
    test.set("install", text("other.install"));
    CHECK(test.error() == ErrorCode::RecipeMissingFile);
    test.set("install", text("../zlib.install"));
    CHECK(test.error() == ErrorCode::RecipeMissingFile);
}

TEST_CASE("a recipe without package() is refused", "[recipe]") {
    ValidationTest test;
    test.dump().functions = {"build"};
    CHECK(test.error() == ErrorCode::RecipeMissingPackageFunction);
}
