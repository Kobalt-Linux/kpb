// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/source_list.hpp"

#include <fstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::recipe::read_sources;
using kpb::recipe::SourceLists;

namespace {

/// A well-formed sha256sums entry made of one repeated digit.
std::string hash_of(char digit) {
    std::string hash;
    hash.assign(64, digit);
    return hash;
}

std::string hash_a() {
    return hash_of('a');
}

std::string hash_b() {
    return hash_of('b');
}

/// A recipe directory with one local file, "fix.patch".
class SourceTest {
public:
    SourceTest() { std::ofstream(directory_.path() / "fix.patch") << "patch\n"; }

    [[nodiscard]] auto read(const std::vector<std::string>& sources,
                            const std::vector<std::string>& sums,
                            const std::vector<std::string>& noextract = {}) const {
        return read_sources({.sources = sources, .sha256sums = sums, .noextract = noextract},
                            directory_.path());
    }

    [[nodiscard]] ErrorCode error_of(const std::vector<std::string>& sources) const {
        const std::vector<std::string> sums(sources.size(), hash_a());
        return read(sources, sums).error().code();
    }

private:
    kpb::tests::TemporaryDirectory directory_;
};

} // namespace

TEST_CASE("sources are named after their URL, a rename or the local file (D123)", "[recipe]") {
    const SourceTest test;
    const auto sources = test.read({"https://zlib.net/zlib-1.3.1.tar.xz?download=1#top",
                                    "z.tar.gz::ftp://example.org/get/42", "fix.patch"},
                                   {hash_a(), hash_b(), hash_a()}, {"fix.patch"});
    REQUIRE(sources);
    REQUIRE(sources->size() == 3);
    CHECK(sources->at(0).name == "zlib-1.3.1.tar.xz");
    CHECK(sources->at(0).url == "https://zlib.net/zlib-1.3.1.tar.xz?download=1#top");
    CHECK(sources->at(0).extract);
    CHECK(sources->at(1).name == "z.tar.gz");
    CHECK(sources->at(1).url == "ftp://example.org/get/42");
    CHECK(sources->at(1).sha256.front() == 0xbb);
    CHECK(sources->at(2).name == "fix.patch");
    CHECK_FALSE(sources->at(2).url);
    CHECK_FALSE(sources->at(2).extract);
}

TEST_CASE("an IPv6 address is not taken for a rename", "[recipe]") {
    const SourceTest test;
    const auto sources = test.read({"http://[::1]/x.tar.gz"}, {hash_a()});
    REQUIRE(sources);
    CHECK(sources->front().name == "x.tar.gz");
}

TEST_CASE("bad sources are errors", "[recipe]") {
    const SourceTest test;
    CHECK(test.error_of({"git+https://example.org/repo.git"}) == ErrorCode::RecipeInvalidValue);
    CHECK(test.error_of({"file:///etc/passwd"}) == ErrorCode::RecipeInvalidValue);
    CHECK(test.error_of({"https://example.org"}) == ErrorCode::RecipeInvalidValue);
    CHECK(test.error_of({"https://example.org/dir/"}) == ErrorCode::RecipeInvalidValue);
    CHECK(test.error_of({"../escape.patch"}) == ErrorCode::RecipeInvalidValue);
    CHECK(test.error_of({"patches/fix.patch"}) == ErrorCode::RecipeInvalidValue);
    CHECK(test.error_of({"new.patch::fix.patch"}) == ErrorCode::RecipeInvalidValue);
    CHECK(test.error_of({"a/b::https://example.org/x"}) == ErrorCode::RecipeInvalidValue);
    CHECK(test.error_of({"missing.patch"}) == ErrorCode::RecipeMissingFile);
    CHECK(test.error_of({"fix.patch", "fix.patch::https://example.org/x"}) ==
          ErrorCode::RecipeDuplicateValue);
}

TEST_CASE("every source needs a valid sha256sums entry", "[recipe]") {
    const SourceTest test;
    CHECK(test.read({"fix.patch"}, {}).error().code() == ErrorCode::RecipeChecksumCount);
    CHECK(test.read({}, {hash_a()}).error().code() == ErrorCode::RecipeChecksumCount);
    CHECK(test.read({"fix.patch"}, {"SKIP"}).error().code() == ErrorCode::RecipeInvalidValue);
    CHECK(test.read({"fix.patch"}, {std::string(64, 'A')}).error().code() ==
          ErrorCode::RecipeInvalidValue);
}

TEST_CASE("noextract must name a source", "[recipe]") {
    const SourceTest test;
    CHECK(test.read({"fix.patch"}, {hash_a()}, {"other.tar.gz"}).error().code() ==
          ErrorCode::RecipeInvalidValue);
}

TEST_CASE("a local source that is a symlink is refused", "[recipe]") {
    const kpb::tests::TemporaryDirectory directory;
    std::ofstream(directory.path() / "fix.patch") << "patch\n";
    std::filesystem::create_symlink("fix.patch", directory.path() / "link.patch");
    const std::vector<std::string> sources = {"link.patch"};
    const std::vector<std::string> sums = {hash_a()};
    const auto read =
        read_sources({.sources = sources, .sha256sums = sums, .noextract = {}}, directory.path());
    REQUIRE_FALSE(read);
    CHECK(read.error().code() == ErrorCode::RecipeMissingFile);
}
