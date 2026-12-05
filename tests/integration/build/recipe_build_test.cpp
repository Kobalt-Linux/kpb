// SPDX-License-Identifier: GPL-3.0-or-later
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>
#include <unistd.h>

#include "build/recipe_build.hpp"
#include "process/user_switch.hpp"
#include "temporary_directory.hpp"
#include "test_root.hpp"

using kpb::core::ErrorCode;

namespace {

/// The user the development container provides for unprivileged work.
constexpr std::string_view build_user = "kpb";

/// A recipe in a directory only root can read, and world-traversable
/// directories for the build, as /var/tmp and /var/cache are.
class RootBuildTest {
public:
    RootBuildTest() {
        if (::geteuid() != 0) {
            SKIP("needs root: run in the development container");
        }
        user_ = kpb::process::find_user(build_user);
        if (!user_) {
            SKIP("needs the user kpb of the development container");
        }
        std::filesystem::permissions(root(), std::filesystem::perms::owner_all |
                                                 std::filesystem::perms::group_read |
                                                 std::filesystem::perms::group_exec |
                                                 std::filesystem::perms::others_read |
                                                 std::filesystem::perms::others_exec);
        std::filesystem::create_directories(recipe());
        std::filesystem::permissions(recipe(), std::filesystem::perms::owner_all);
        std::filesystem::create_directories(root() / "builds");
        settings_.build_root = root() / "builds";
        settings_.package_destination = root() / "packages";
        settings_.source_cache = root() / "sources";
        settings_.libexec_directory = KPB_SOURCE_LIBEXEC_DIR;
        settings_.system_root = root() / "system";
        settings_.machine = "x86_64";
        settings_.build_user = std::string(build_user);
    }

    [[nodiscard]] std::filesystem::path root() const { return directory_.path(); }
    [[nodiscard]] std::filesystem::path recipe() const { return root() / "hello"; }
    [[nodiscard]] kpb::build::BuildSettings& settings() { return settings_; }
    [[nodiscard]] kpb::process::UserIds user() const {
        return user_.value_or(kpb::process::UserIds{});
    }

    void write_recipe(const std::string& body) const {
        std::ofstream(recipe() / "KPBUILD")
            << "pkgname=hello\npkgver=1.0\npkgrel=1\npkgdesc='Says hello'\nlicense=(MIT)\n"
               "arch=(any)\n"
            << body;
    }

    [[nodiscard]] auto build() const {
        const std::vector<std::string> environment = {"PATH=/usr/bin:/bin",
                                                      "SOURCE_DATE_EPOCH=1700000000"};
        const kpb::fetch::Downloader no_download =
            [](const std::string& url, const std::filesystem::path& /*file*/)
            -> kpb::core::Expected<void> {
            return std::unexpected(kpb::core::Error(ErrorCode::SourceDownloadFailed, {url}));
        };
        const std::filesystem::path recipe_directory = recipe();
        return kpb::build::build_recipe({.recipe_directory = recipe_directory,
                                         .settings = settings_,
                                         .caller_environment = environment,
                                         .download = no_download,
                                         .run_check = true,
                                         .keep_directory = false,
                                         .clean_on_failure = true});
    }

private:
    kpb::tests::TemporaryDirectory directory_;
    kpb::build::BuildSettings settings_;
    std::optional<kpb::process::UserIds> user_;
};

} // namespace

TEST_CASE("as root, the recipe is built by the build user and the package installs (D14, D48)",
          "[integration]") {
    RootBuildTest test;
    test.write_recipe(R"sh(attrs=('usr/bin/hello mode=4755')
package() {
    install -Dm755 /dev/stdin "$pkgdir/usr/bin/hello" <<< '#!/bin/sh'
    mkdir -p "$pkgdir/usr/share/hello"
    id -u > "$pkgdir/usr/share/hello/builder"
}
)sh");
    const auto outcome = test.build();
    REQUIRE(outcome);
    CHECK(std::filesystem::is_empty(test.settings().build_root));

    struct stat status{};
    REQUIRE(::stat(outcome->package.c_str(), &status) == 0);
    CHECK(status.st_uid == 0);

    const kpb::tests::TestRoot target;
    target.install({outcome->package});
    CHECK(target.read("usr/share/hello/builder") == std::to_string(test.user().uid) + "\n");
    REQUIRE(::lstat((target.path() / "usr/bin/hello").c_str(), &status) == 0);
    CHECK((status.st_mode & 07777U) == 04755U);
    CHECK(status.st_uid == 0);
}

TEST_CASE("as root, the phases cannot write where the build user cannot", "[integration]") {
    RootBuildTest test;
    const std::filesystem::path forbidden = test.root() / "root-only";
    std::filesystem::create_directory(forbidden);
    test.write_recipe("package() { touch '" + forbidden.string() + "/written'; }\n");
    const auto outcome = test.build();
    REQUIRE_FALSE(outcome);
    CHECK(outcome.error().error.code() == ErrorCode::BuildPhaseFailed);
    CHECK_FALSE(std::filesystem::exists(forbidden / "written"));
}

TEST_CASE("as root, a missing build user stops the build (D14)", "[integration]") {
    RootBuildTest test;
    test.settings().build_user = "kpb-no-such-user";
    test.write_recipe("package() { :; }\n");
    const auto outcome = test.build();
    REQUIRE_FALSE(outcome);
    CHECK(outcome.error().error.code() == ErrorCode::BuildUserMissing);
}
