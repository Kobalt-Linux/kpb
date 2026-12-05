// SPDX-License-Identifier: GPL-3.0-or-later
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "core/hex.hpp"
#include "fetch/source_fetcher.hpp"
#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::fetch::fetch_sources;
using kpb::recipe::SourceEntry;

namespace {

/// SHA-256 of "hello\n".
constexpr std::string_view hello_hash =
    "5891b5b522d5df086d0ff0b110fbd9d21bb4fc7163af34d08286a2e846f6be03";

void write(const std::filesystem::path& file, const std::string& content) {
    std::ofstream(file) << content;
}

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

SourceEntry source(std::string name, std::optional<std::string> url = std::nullopt) {
    // An empty digest would make every test fail on the hash, so it cannot pass silently.
    const auto digest = kpb::core::sha256_from_hex(hello_hash).value_or(kpb::core::Sha256Digest{});
    return {.name = std::move(name), .url = std::move(url), .sha256 = digest, .extract = true};
}

/// A recipe directory, a source cache and a fake downloader that counts calls
/// and writes `served` to the file it is given.
class FetchTest {
public:
    std::string served = "hello\n";
    int downloads = 0;

    [[nodiscard]] const std::filesystem::path& recipe() const { return recipe_.path(); }
    [[nodiscard]] const std::filesystem::path& cache() const { return cache_.path(); }

    [[nodiscard]] std::filesystem::path cached(const std::string& name) const {
        return cache() / hello_hash / name;
    }

    auto fetch(const std::vector<SourceEntry>& sources) {
        const kpb::fetch::Downloader download = [this](const std::string& /*url*/,
                                                       const std::filesystem::path& destination)
            -> kpb::core::Expected<void> {
            ++downloads;
            write(destination, served);
            return {};
        };
        return fetch_sources({.sources = sources,
                              .recipe_directory = recipe(),
                              .source_cache = cache(),
                              .download = download});
    }

private:
    kpb::tests::TemporaryDirectory recipe_;
    kpb::tests::TemporaryDirectory cache_;
};

} // namespace

TEST_CASE("a local source is checked in the recipe directory", "[fetch]") {
    FetchTest test;
    write(test.recipe() / "fix.patch", "hello\n");
    const auto fetched = test.fetch({source("fix.patch")});
    REQUIRE(fetched);
    CHECK(fetched->front().file == test.recipe() / "fix.patch");
    CHECK(test.downloads == 0);
}

TEST_CASE("a local source with another content is refused", "[fetch]") {
    FetchTest test;
    write(test.recipe() / "fix.patch", "changed\n");
    const auto fetched = test.fetch({source("fix.patch")});
    REQUIRE_FALSE(fetched);
    CHECK(fetched.error().code() == ErrorCode::SourceHashMismatch);
}

TEST_CASE("a download goes to the cache under its hash and is reused (D124)", "[fetch]") {
    FetchTest test;
    const std::vector<SourceEntry> sources = {source("a.tar.gz", "https://example.org/a.tar.gz")};

    const auto first = test.fetch(sources);
    REQUIRE(first);
    CHECK(first->front().file == test.cached("a.tar.gz"));
    CHECK(read(test.cached("a.tar.gz")) == "hello\n");
    CHECK_FALSE(std::filesystem::exists(test.cached("a.tar.gz.part")));

    const auto second = test.fetch(sources);
    REQUIRE(second);
    CHECK(test.downloads == 1);
}

TEST_CASE("a download with the wrong hash leaves nothing in the cache", "[fetch]") {
    FetchTest test;
    test.served = "tampered\n";
    const auto fetched = test.fetch({source("a.tar.gz", "https://example.org/a.tar.gz")});
    REQUIRE_FALSE(fetched);
    CHECK(fetched.error().code() == ErrorCode::SourceHashMismatch);
    CHECK_FALSE(std::filesystem::exists(test.cached("a.tar.gz")));
    CHECK_FALSE(std::filesystem::exists(test.cached("a.tar.gz.part")));
}

TEST_CASE("a damaged file in the cache is reported, not used", "[fetch]") {
    FetchTest test;
    std::filesystem::create_directories(test.cached("a.tar.gz").parent_path());
    write(test.cached("a.tar.gz"), "damaged\n");
    const auto fetched = test.fetch({source("a.tar.gz", "https://example.org/a.tar.gz")});
    REQUIRE_FALSE(fetched);
    CHECK(fetched.error().code() == ErrorCode::SourceHashMismatch);
    CHECK(test.downloads == 0);
}
