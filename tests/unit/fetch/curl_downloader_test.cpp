// SPDX-License-Identifier: GPL-3.0-or-later
#include "fetch/curl_downloader.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "core/hex.hpp"
#include "fetch/source_fetcher.hpp"
#include "temporary_directory.hpp"
#include "test_http_server.hpp"

using kpb::core::ErrorCode;
using kpb::fetch::curl_downloader;
using kpb::tests::TestHttpServer;
using kpb::tests::TestResponse;

namespace {

/// SHA-256 of "hello\n".
constexpr std::string_view hello_hash =
    "5891b5b522d5df086d0ff0b110fbd9d21bb4fc7163af34d08286a2e846f6be03";

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

std::map<std::string, TestResponse> routes() {
    return {
        {"/hello.tar.gz", {.status = 200, .body = "hello\n", .location = {}}},
        {"/moved", {.status = 302, .body = {}, .location = "/hello.tar.gz"}},
        {"/to-file", {.status = 302, .body = {}, .location = "file:///etc/passwd"}},
        {"/tampered.tar.gz", {.status = 200, .body = "tampered\n", .location = {}}},
    };
}

/// Downloads `path` from `server` into a fresh file.
class DownloadTest {
public:
    TestHttpServer server{routes()};

    [[nodiscard]] std::filesystem::path destination() const { return directory_.path() / "file"; }

    [[nodiscard]] auto download(const std::string& path) const {
        return curl_downloader()(server.url(path), destination());
    }

private:
    kpb::tests::TemporaryDirectory directory_;
};

} // namespace

TEST_CASE("a file is downloaded over http", "[fetch]") {
    const DownloadTest test;
    REQUIRE(test.download("/hello.tar.gz"));
    CHECK(read(test.destination()) == "hello\n");
}

TEST_CASE("redirects are followed (D138)", "[fetch]") {
    const DownloadTest test;
    REQUIRE(test.download("/moved"));
    CHECK(read(test.destination()) == "hello\n");
}

TEST_CASE("a redirect to another protocol is refused (D138)", "[fetch]") {
    const DownloadTest test;
    const auto downloaded = test.download("/to-file");
    REQUIRE_FALSE(downloaded);
    CHECK(downloaded.error().code() == ErrorCode::SourceDownloadFailed);
    CHECK_FALSE(std::filesystem::exists(test.destination()));
}

TEST_CASE("an HTTP error is a failure and leaves no file (D141, D143)", "[fetch]") {
    const DownloadTest test;
    const auto downloaded = test.download("/missing");
    REQUIRE_FALSE(downloaded);
    CHECK(downloaded.error().code() == ErrorCode::SourceDownloadFailed);
    CHECK(downloaded.error().params().front() == test.server.url("/missing"));
    CHECK(downloaded.error().params().back().contains("404"));
    CHECK_FALSE(std::filesystem::exists(test.destination()));
}

TEST_CASE("a URL outside https, http and ftp is refused (D125)", "[fetch]") {
    const kpb::tests::TemporaryDirectory directory;
    const auto downloaded = curl_downloader()("file:///etc/passwd", directory.path() / "file");
    REQUIRE_FALSE(downloaded);
    CHECK(downloaded.error().code() == ErrorCode::SourceDownloadFailed);
}

TEST_CASE("downloads reach the cache only with the right hash (D124)", "[fetch]") {
    const TestHttpServer server(routes());
    const kpb::tests::TemporaryDirectory recipe;
    const kpb::tests::TemporaryDirectory cache;
    const auto digest = kpb::core::sha256_from_hex(hello_hash).value_or(kpb::core::Sha256Digest{});
    const std::vector<kpb::recipe::SourceEntry> good = {
        {.name = "hello.tar.gz", .url = server.url("/moved"), .sha256 = digest, .extract = true}};
    const std::vector<kpb::recipe::SourceEntry> bad = {{.name = "t.tar.gz",
                                                        .url = server.url("/tampered.tar.gz"),
                                                        .sha256 = digest,
                                                        .extract = true}};
    const kpb::fetch::Downloader download = curl_downloader();

    const auto fetched = kpb::fetch::fetch_sources({.sources = good,
                                                    .recipe_directory = recipe.path(),
                                                    .source_cache = cache.path(),
                                                    .download = download});
    REQUIRE(fetched);
    CHECK(read(cache.path() / hello_hash / "hello.tar.gz") == "hello\n");

    const auto refused = kpb::fetch::fetch_sources({.sources = bad,
                                                    .recipe_directory = recipe.path(),
                                                    .source_cache = cache.path(),
                                                    .download = download});
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code() == ErrorCode::SourceHashMismatch);
    CHECK_FALSE(std::filesystem::exists(cache.path() / hello_hash / "t.tar.gz"));
}
