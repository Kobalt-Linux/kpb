// SPDX-License-Identifier: GPL-3.0-or-later
#include "fetch/cache_cleaning.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::fetch::CacheCleanRequest;
using kpb::fetch::plan_cache_cleaning;

namespace {

constexpr std::string_view hash_a =
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
constexpr std::string_view hash_b =
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";

/// A package cache and a source cache with a bit of everything.
struct CacheTest {
    kpb::tests::TemporaryDirectory packages;
    kpb::tests::TemporaryDirectory sources;

    CacheTest() {
        for (const char* name :
             {"tool-1.0-1-any.kpkg.tar.zst", "tool-1.0-1-any.log", "tool-0.9-1-any.kpkg.tar.zst",
              "tool-0.9-1-any.log", "notes.txt", "new-1-1-any.kpkg.tar.zst.part"}) {
            std::ofstream(packages.path() / name) << "data";
        }
        std::filesystem::create_symlink(packages.path() / "tool-0.9-1-any.kpkg.tar.zst",
                                        packages.path() / "link-1-1-any.kpkg.tar.zst");
        std::filesystem::create_directory(sources.path() / hash_a);
        std::ofstream(sources.path() / hash_a / "src.tar.gz") << "12345";
        std::filesystem::create_directory(sources.path() / hash_b);
        std::ofstream(sources.path() / hash_b / "src.tar.gz.part") << "1";
        std::filesystem::create_directory(sources.path() / "not-a-hash");
    }

    [[nodiscard]] std::vector<std::string> planned(bool all) const {
        const CacheCleanRequest request{.package_cache = packages.path(),
                                        .source_cache = sources.path(),
                                        .installed_packages = {"tool-1.0-1-any.kpkg.tar.zst"},
                                        .all = all};
        std::vector<std::string> names;
        for (const auto& entry : plan_cache_cleaning(request)) {
            names.push_back(entry.path.filename().string());
        }
        return names;
    }
};

} // namespace

TEST_CASE("clean keeps installed versions and takes only what KPB made (D171, D173)", "[fetch]") {
    const CacheTest test;
    CHECK(test.planned(false) == std::vector<std::string>{"tool-0.9-1-any.kpkg.tar.zst",
                                                          "tool-0.9-1-any.log",
                                                          std::string(hash_a)});
}

TEST_CASE("clean --all also takes the installed versions (D171)", "[fetch]") {
    const CacheTest test;
    CHECK(test.planned(true) ==
          std::vector<std::string>{"tool-0.9-1-any.kpkg.tar.zst", "tool-0.9-1-any.log",
                                   "tool-1.0-1-any.kpkg.tar.zst", "tool-1.0-1-any.log",
                                   std::string(hash_a)});
}

TEST_CASE("the planned entries are removed, and only them", "[fetch]") {
    const CacheTest test;
    const CacheCleanRequest request{.package_cache = test.packages.path(),
                                    .source_cache = test.sources.path(),
                                    .installed_packages = {},
                                    .all = true};
    const auto entries = plan_cache_cleaning(request);
    CHECK(entries.back().bytes == 5);
    CHECK(kpb::fetch::remove_cache_entries(entries).empty());
    CHECK_FALSE(std::filesystem::exists(test.sources.path() / hash_a));
    CHECK(std::filesystem::exists(test.sources.path() / hash_b));
    CHECK(std::filesystem::exists(test.packages.path() / "notes.txt"));
    CHECK(std::filesystem::is_symlink(test.packages.path() / "link-1-1-any.kpkg.tar.zst"));
}

TEST_CASE("a missing cache has nothing to clean", "[fetch]") {
    const CacheCleanRequest request{.package_cache = "/nonexistent/pkg",
                                    .source_cache = "/nonexistent/src",
                                    .installed_packages = {},
                                    .all = true};
    CHECK(plan_cache_cleaning(request).empty());
}
