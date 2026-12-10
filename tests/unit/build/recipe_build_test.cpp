// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/recipe_build.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "core/hex.hpp"
#include "fetch/file_checksum.hpp"
#include "package/package_file.hpp"
#include "temporary_directory.hpp"
#include "test_archive.hpp"

using kpb::build::BuildRequest;
using kpb::build::BuildSettings;
using kpb::core::ErrorCode;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

std::vector<std::string> manifest_paths(const kpb::package::PackageFile& package) {
    std::vector<std::string> paths;
    for (const auto& entry : package.manifest()) {
        paths.push_back(entry.path);
    }
    return paths;
}

std::string hash_of(const std::filesystem::path& file) {
    const auto digest = kpb::fetch::sha256_of_file(file);
    return digest ? kpb::core::to_lowercase_hex(*digest) : std::string{};
}

/// A recipe directory named "hello" with one source archive, and the
/// directories a build needs, all under one temporary directory.
class BuildTest {
public:
    std::vector<std::string> environment = {"PATH=/usr/bin:/bin", "SOURCE_DATE_EPOCH=1700000000",
                                            "KPB_TEST_LEAK=yes"};
    bool run_check = true;
    bool clean_on_failure = false;
    /// What the build reported through its events (BuildEvents).
    mutable std::vector<std::string> phases;
    mutable std::string output;

    BuildTest() {
        std::filesystem::create_directories(recipe());
        const std::vector<kpb::tests::TestEntry> entries = {
            kpb::tests::directory_entry("hello-1.0"),
            kpb::tests::file_entry("hello-1.0/hello.sh", "#!/bin/sh\necho hello\n", 0755)};
        kpb::tests::write_test_archive(recipe() / "hello-1.0.tar.gz", entries,
                                       kpb::tests::TestCompression::Gzip);
        settings_.build_root = root() / "builds";
        settings_.package_destination = root() / "packages";
        settings_.source_cache = root() / "sources";
        settings_.libexec_directory = KPB_SOURCE_LIBEXEC_DIR;
        settings_.system_root = root() / "system";
        settings_.machine = "x86_64";
        settings_.packager = "Tester <tester@example.org>";
        settings_.flags.cflags = "-O2";
        std::filesystem::create_directories(settings_.build_root);
    }

    [[nodiscard]] std::filesystem::path root() const { return directory_.path(); }
    [[nodiscard]] std::filesystem::path recipe() const { return root() / "hello"; }
    [[nodiscard]] BuildSettings& settings() { return settings_; }

    /// Writes the KPBUILD: the header below, then `functions`.
    void write_recipe(std::string_view extra, std::string_view functions) const {
        std::ofstream(recipe() / "KPBUILD")
            << "pkgname=hello\npkgver=1.0\npkgrel=1\npkgdesc='Says hello'\nlicense=(MIT)\n"
               "arch=(any)\nsource=(hello-1.0.tar.gz)\nsha256sums=("
            << hash_of(recipe() / "hello-1.0.tar.gz") << ")\n"
            << extra << "\n"
            << functions;
    }

    [[nodiscard]] auto build() const {
        const kpb::fetch::Downloader no_download =
            [](const std::string& url,
               const std::filesystem::path& /*file*/) -> kpb::core::Expected<void> {
            return std::unexpected(kpb::core::Error(ErrorCode::SourceDownloadFailed, {url}));
        };
        const kpb::build::BuildEvents events{
            .phase_started = [this](std::string_view phase) { phases.emplace_back(phase); },
            .output = [this](std::string_view data) { output += data; }};
        const std::filesystem::path recipe_directory = recipe();
        return kpb::build::build_recipe({.recipe_directory = recipe_directory,
                                         .settings = settings_,
                                         .caller_environment = environment,
                                         .download = no_download,
                                         .events = events,
                                         .run_check = run_check,
                                         .keep_directory = false,
                                         .clean_on_failure = clean_on_failure});
    }

    [[nodiscard]] bool build_root_is_empty() const {
        return std::filesystem::is_empty(settings_.build_root);
    }

private:
    kpb::tests::TemporaryDirectory directory_;
    BuildSettings settings_;
};

constexpr std::string_view all_phases = R"sh(
prepare() { echo "prepare in $PWD"; touch "$srcdir/prepared"; }
build() { echo "build with $CFLAGS for $CARCH"; test -f "$srcdir/prepared"; }
check() { echo "check"; touch "$srcdir/checked"; }
package() {
    echo "leak=${KPB_TEST_LEAK-none} home=$HOME"
    install -Dm755 hello-1.0/hello.sh "$pkgdir/usr/bin/hello"
    if [[ -f "$srcdir/checked" ]]; then touch "$pkgdir/usr/bin/checked"; fi
}
)sh";

} // namespace

TEST_CASE("a recipe is built into a package in PKGDEST", "[build]") {
    BuildTest test;
    test.write_recipe("", all_phases);
    const auto outcome = test.build();
    REQUIRE(outcome);

    CHECK(outcome->package == test.root() / "packages/hello-1.0-1-any.kpkg.tar.zst");
    CHECK(outcome->log == test.root() / "packages/hello-1.0-1-any.log");
    CHECK_FALSE(outcome->kept_directory);
    CHECK(test.build_root_is_empty());

    const auto package = kpb::package::PackageFile::open(outcome->package);
    REQUIRE(package);
    CHECK(manifest_paths(*package) ==
          std::vector<std::string>{"usr", "usr/bin", "usr/bin/checked", "usr/bin/hello"});
    CHECK(package->info().pkgname == "hello");
    CHECK(package->info().arch == "any");
    CHECK(package->info().builddate == 1700000000);
    CHECK(package->info().packager == "Tester <tester@example.org>");
}

TEST_CASE("the phases run in order, in their environment, with output in the log", "[build]") {
    BuildTest test;
    test.write_recipe("", all_phases);
    const auto outcome = test.build();
    REQUIRE(outcome);
    const std::string log = read(outcome->log);
    CHECK(log.contains("prepare in "));
    CHECK(log.contains("/src\n"));
    CHECK(log.contains("build with -O2 for x86_64"));
    CHECK(log.contains("check\n"));
    CHECK(log.contains("leak=none home="));
}

TEST_CASE("the frontend hears of each phase and gets the output (D132)", "[build]") {
    BuildTest test;
    test.write_recipe("echo 'printed while reading'", all_phases);
    const auto outcome = test.build();
    REQUIRE(outcome);
    CHECK(test.phases == std::vector<std::string>{"prepare", "build", "check", "package"});
    CHECK(test.output == read(outcome->log));
    CHECK(test.output.contains("printed while reading"));
}

TEST_CASE("--nocheck and !check skip check()", "[build]") {
    BuildTest test;
    test.run_check = false;
    test.write_recipe("", all_phases);
    const auto skipped = test.build();
    REQUIRE(skipped);
    CHECK_FALSE(read(skipped->log).contains("check\n"));

    test.run_check = true;
    test.write_recipe("options=('!check')", all_phases);
    const auto disabled = test.build();
    REQUIRE(disabled);
    CHECK_FALSE(read(disabled->log).contains("check\n"));
}

TEST_CASE("a failing phase keeps the build directory (D33)", "[build]") {
    BuildTest test;
    test.write_recipe("", "build() { false; echo not reached; }\npackage() { :; }\n");
    const auto outcome = test.build();
    REQUIRE_FALSE(outcome);
    CHECK(outcome.error().error.code() == ErrorCode::BuildPhaseFailed);
    CHECK(outcome.error().error.params() == std::vector<std::string>{"build"});
    REQUIRE(outcome.error().kept_directory);
    const std::filesystem::path kept = outcome.error().kept_directory.value_or("");
    CHECK(kept.parent_path() == test.settings().build_root);
    CHECK(kept.filename().string().starts_with("kpb-hello."));
    CHECK(std::filesystem::exists(kept / "src/hello-1.0/hello.sh"));
    CHECK_FALSE(read(kept / "build.log").contains("not reached"));
}

TEST_CASE("--clean removes the build directory even after a failure", "[build]") {
    BuildTest test;
    test.clean_on_failure = true;
    test.write_recipe("", "package() { false; }\n");
    const auto outcome = test.build();
    REQUIRE_FALSE(outcome);
    CHECK_FALSE(outcome.error().kept_directory);
    CHECK(test.build_root_is_empty());
}

TEST_CASE("missing build dependencies are all listed (D130)", "[build]") {
    BuildTest test;
    test.write_recipe("depends=(glibc)\nmakedepends=('cmake>=3')\ncheckdepends=(python)",
                      all_phases);
    const auto outcome = test.build();
    REQUIRE_FALSE(outcome);
    CHECK(outcome.error().error.code() == ErrorCode::BuildMissingDependencies);
    CHECK(outcome.error().error.params() ==
          std::vector<std::string>{"glibc", "cmake>=3", "python"});

    test.run_check = false;
    const auto without_check = test.build();
    REQUIRE_FALSE(without_check);
    CHECK(without_check.error().error.params() == std::vector<std::string>{"glibc", "cmake>=3"});
}

TEST_CASE("a missing dependency named twice is listed once", "[build]") {
    BuildTest test;
    test.write_recipe("depends=(glibc)\nmakedepends=(glibc)", all_phases);
    const auto outcome = test.build();
    REQUIRE_FALSE(outcome);
    CHECK(outcome.error().error.params() == std::vector<std::string>{"glibc"});
}

TEST_CASE("a source with the wrong hash stops the build before the phases", "[build]") {
    BuildTest test;
    test.write_recipe("", all_phases);
    std::ofstream(test.recipe() / "hello-1.0.tar.gz", std::ios::app) << "tampered";
    const auto outcome = test.build();
    REQUIRE_FALSE(outcome);
    CHECK(outcome.error().error.code() == ErrorCode::SourceHashMismatch);
}

TEST_CASE("the recipe directory is copied, symlinks included (D131)", "[build]") {
    BuildTest test;
    std::filesystem::create_symlink("/etc/hostname", test.recipe() / "outside");
    test.write_recipe("", R"sh(package() {
    test -L "$startdir/outside"
    echo "target=$(readlink "$startdir/outside")"
    mkdir -p "$pkgdir/usr"
})sh");
    const auto outcome = test.build();
    REQUIRE(outcome);
    CHECK(read(outcome->log).contains("target=/etc/hostname"));
}
