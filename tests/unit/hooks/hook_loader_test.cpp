// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/hook_loader.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <unistd.h>

#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::core::WarningCode;
using kpb::hooks::HookLoadOptions;
using kpb::hooks::load_hooks;

namespace {

std::string hook_text(const std::string& exec) {
    return "[Trigger]\nType = Package\nOperation = Install\nTarget = *\n"
           "[Action]\nWhen = PostTransaction\nExec = " +
           exec + "\n";
}

/// A root with both hook directories, owned by the current user.
struct HookRoot {
    kpb::tests::TemporaryDirectory directory;
    std::filesystem::path system = directory.path() / "usr" / "share" / "kpb" / "hooks";
    std::filesystem::path admin = directory.path() / "etc" / "kpb" / "hooks";

    HookRoot() {
        std::filesystem::create_directories(system);
        std::filesystem::create_directories(admin);
    }

    static void write(const std::filesystem::path& file, const std::string& text) {
        std::ofstream(file) << text;
        std::filesystem::permissions(
            file, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write |
                      std::filesystem::perms::group_read | std::filesystem::perms::others_read);
    }

    [[nodiscard]] HookLoadOptions options(bool invalid_is_error = true) const {
        return HookLoadOptions{.root = directory.path(),
                               .trusted_owner = ::geteuid(),
                               .invalid_is_error = invalid_is_error};
    }
};

std::vector<std::string> names_of(const kpb::hooks::LoadedHooks& loaded) {
    std::vector<std::string> names;
    names.reserve(loaded.hooks.size());
    for (const auto& hook : loaded.hooks) {
        names.push_back(hook.name);
    }
    return names;
}

} // namespace

TEST_CASE("hooks from both directories are loaded in file name order", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "50-b.hook", hook_text("/bin/b"));
    HookRoot::write(root.admin / "10-a.hook", hook_text("/bin/a"));
    HookRoot::write(root.system / "README", "not a hook");

    const auto loaded = load_hooks(root.options()).value();
    CHECK(names_of(loaded) == std::vector<std::string>{"10-a.hook", "50-b.hook"});
    CHECK(loaded.warnings.empty());
}

TEST_CASE("a file in /etc replaces the packaged one", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "30-x.hook", hook_text("/bin/packaged"));
    HookRoot::write(root.admin / "30-x.hook", hook_text("/bin/administrator"));
    const auto loaded = load_hooks(root.options()).value();
    REQUIRE(loaded.hooks.size() == 1);
    CHECK(loaded.hooks[0].command.front() == "/bin/administrator");
}

TEST_CASE("a symlink to /dev/null disables a hook", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "30-x.hook", hook_text("/bin/packaged"));
    std::filesystem::create_symlink("/dev/null", root.admin / "30-x.hook");
    CHECK(load_hooks(root.options()).value().hooks.empty());
}

TEST_CASE("files writable by others are ignored with a warning (D56)", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "30-x.hook", hook_text("/bin/x"));
    std::filesystem::permissions(root.system / "30-x.hook", std::filesystem::perms::group_write,
                                 std::filesystem::perm_options::add);
    const auto loaded = load_hooks(root.options()).value();
    CHECK(loaded.hooks.empty());
    REQUIRE(loaded.warnings.size() == 1);
    CHECK(loaded.warnings[0].code() == WarningCode::HookUntrusted);
}

TEST_CASE("a directory writable by others is ignored entirely (D56)", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "30-x.hook", hook_text("/bin/x"));
    std::filesystem::permissions(root.system, std::filesystem::perms::others_write,
                                 std::filesystem::perm_options::add);
    const auto loaded = load_hooks(root.options()).value();
    CHECK(loaded.hooks.empty());
    CHECK(loaded.warnings.at(0).code() == WarningCode::HookUntrusted);
}

TEST_CASE("files of another owner are ignored", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "30-x.hook", hook_text("/bin/x"));
    HookLoadOptions options = root.options();
    options.trusted_owner = ::geteuid() + 1;
    CHECK(load_hooks(options).value().hooks.empty());
}

TEST_CASE("an invalid hook stops loading or is skipped, as asked (D56)", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "10-ok.hook", hook_text("/bin/ok"));
    HookRoot::write(root.system / "20-bad.hook", "[Trigger]\nType = Nonsense\n");

    const auto strict = load_hooks(root.options(true));
    REQUIRE_FALSE(strict);
    CHECK(strict.error().code() == ErrorCode::HookInvalidField);

    const auto lenient = load_hooks(root.options(false)).value();
    CHECK(names_of(lenient) == std::vector<std::string>{"10-ok.hook"});
    REQUIRE(lenient.warnings.size() == 1);
    CHECK(lenient.warnings[0].code() == WarningCode::HookInvalidIgnored);
}

TEST_CASE("a root without hook directories has no hooks", "[hooks]") {
    const kpb::tests::TemporaryDirectory empty;
    const auto loaded =
        load_hooks({.root = empty.path(), .trusted_owner = ::geteuid(), .invalid_is_error = true})
            .value();
    CHECK(loaded.hooks.empty());
    CHECK(loaded.warnings.empty());
}

TEST_CASE("a hook that is a symlink is ignored with a warning (D183)", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "real.conf", hook_text("/bin/linked"));
    std::filesystem::create_symlink(root.system / "real.conf", root.admin / "40-link.hook");
    const auto loaded = load_hooks(root.options()).value();
    CHECK(loaded.hooks.empty());
    REQUIRE(loaded.warnings.size() == 1);
    CHECK(loaded.warnings[0].code() == WarningCode::HookUntrusted);
}

TEST_CASE("a parent writable by others makes a hook directory untrusted (D183)", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.admin / "10-a.hook", hook_text("/bin/a"));
    HookRoot::write(root.system / "20-b.hook", hook_text("/bin/b"));
    std::filesystem::permissions(root.directory.path() / "etc" / "kpb",
                                 std::filesystem::perms::others_write,
                                 std::filesystem::perm_options::add);
    const auto loaded = load_hooks(root.options()).value();
    CHECK(names_of(loaded) == std::vector<std::string>{"20-b.hook"});
    REQUIRE(loaded.warnings.size() == 1);
    CHECK(loaded.warnings[0].code() == WarningCode::HookUntrusted);
}

TEST_CASE("a hook directory reached through a symlink is untrusted (D203)", "[hooks]") {
    const HookRoot root;
    HookRoot::write(root.system / "20-b.hook", hook_text("/bin/b"));
    // etc/kpb points at a directory that looks trusted, but is not the checked chain.
    const std::filesystem::path other = root.directory.path() / "other";
    std::filesystem::create_directories(other / "hooks");
    HookRoot::write(other / "hooks" / "10-a.hook", hook_text("/bin/a"));
    std::filesystem::remove_all(root.directory.path() / "etc" / "kpb");
    std::filesystem::create_directory_symlink("../other", root.directory.path() / "etc" / "kpb");

    const auto loaded = load_hooks(root.options()).value();
    CHECK(names_of(loaded) == std::vector<std::string>{"20-b.hook"});
    REQUIRE(loaded.warnings.size() == 1);
    CHECK(loaded.warnings[0].code() == WarningCode::HookUntrusted);
}
