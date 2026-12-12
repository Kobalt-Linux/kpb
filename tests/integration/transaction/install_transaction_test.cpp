// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/install_transaction.hpp"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#include "db/database.hpp"
#include "db/database_paths.hpp"
#include "db/package_store.hpp"
#include "db/transaction_lock.hpp"
#include "db/transaction_log.hpp"
#include "temporary_directory.hpp"
#include "test_database.hpp"
#include "test_root.hpp"

using kpb::core::ErrorCode;
using kpb::core::WarningCode;
using kpb::db::TransactionAction;
using kpb::tests::directory_entry;
using kpb::tests::file_entry;
using kpb::tests::parents_of;
using kpb::tests::symlink_entry;
using kpb::tests::TestEntry;
using kpb::tests::TestPackage;
using kpb::tests::TestRoot;
using kpb::transaction::InstallTransaction;

namespace {

/// A package with files at `paths`, each holding "<name> <version>", plus parents.
TestPackage package_with(const std::string& name, const std::vector<std::string>& paths,
                         const std::string& version = "1.0-1") {
    TestPackage package;
    package.name = name;
    package.version = version;
    std::string content = name;
    content += ' ';
    content += version;
    for (const std::string& path : paths) {
        for (TestEntry& parent : parents_of(path)) {
            if (std::ranges::find(package.payload, parent.path, &TestEntry::path) ==
                package.payload.end()) {
                package.payload.push_back(std::move(parent));
            }
        }
        package.payload.push_back(file_entry(path, content));
    }
    return package;
}

std::vector<ErrorCode> codes_of(const std::vector<kpb::core::Error>& problems) {
    std::vector<ErrorCode> codes;
    codes.reserve(problems.size());
    for (const auto& problem : problems) {
        codes.push_back(problem.code());
    }
    return codes;
}

bool has_warning(const std::vector<kpb::core::Warning>& warnings, WarningCode code) {
    return std::ranges::any_of(warnings,
                               [&](const auto& warning) { return warning.code() == code; });
}

/// Reads the installed record of a package, through a read-only connection.
std::optional<kpb::db::PackageRecord> find_installed(const TestRoot& root,
                                                     const std::string& name) {
    auto database = kpb::db::Database::open_read_only_in(root.path()).value();
    kpb::db::PackageStore store(database);
    return store.find(name).value();
}

/// Like find_installed(), for a package that must be there.
kpb::db::PackageRecord installed(const TestRoot& root, const std::string& name) {
    auto record = find_installed(root, name);
    if (!record) {
        throw std::runtime_error("not installed: " + name);
    }
    return std::move(*record);
}

mode_t mode_of(const std::filesystem::path& path) {
    struct stat status{};
    REQUIRE(::lstat(path.c_str(), &status) == 0);
    return status.st_mode & 07777U;
}

} // namespace

TEST_CASE("a package is installed into an empty root", "[integration]") {
    const TestRoot root;
    TestPackage package = package_with("tool", {"usr/bin/tool", "usr/share/tool/data"});
    package.payload.push_back(symlink_entry("usr/bin/tool-link", "tool"));
    package.payload.push_back(file_entry("usr/bin/helper", "#!/bin/sh\n", 0755));

    auto planned = InstallTransaction::plan(root.install_options({root.package(package)}));
    REQUIRE(planned);
    CHECK(planned->problems().empty());
    REQUIRE(planned->items().size() == 1);
    CHECK(planned->items()[0].action == TransactionAction::Install);

    const auto result = planned->execute();
    REQUIRE(result);

    CHECK(root.read("usr/bin/tool") == "tool 1.0-1");
    CHECK(std::filesystem::read_symlink(root.path() / "usr/bin/tool-link") == "tool");
    CHECK(mode_of(root.path() / "usr/bin/helper") == 0755);
    CHECK_FALSE(root.exists("usr/bin/tool.kpb-tmp"));

    const auto record = installed(root, "tool");
    CHECK(record.files.size() == 4);
    CHECK(record.origin == "local");
}

TEST_CASE("an upgrade replaces files and deletes those the new version dropped", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"usr/bin/tool", "usr/lib/tool/old"}))});

    auto planned = InstallTransaction::plan(
        root.install_options({root.package(package_with("tool", {"usr/bin/tool"}, "2.0-1"))}));
    REQUIRE(planned);
    CHECK(planned->items()[0].action == TransactionAction::Upgrade);
    CHECK(planned->items()[0].old_version == "1.0-1");
    REQUIRE(planned->execute());

    CHECK(root.read("usr/bin/tool") == "tool 2.0-1");
    CHECK_FALSE(root.exists("usr/lib/tool/old"));
    CHECK_FALSE(root.exists("usr/lib/tool")); // empty and no longer referenced (D110)
    CHECK(installed(root, "tool").pkgver == "2.0");
}

TEST_CASE("the same or an older version needs --reinstall or --downgrade", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"usr/bin/tool"}, "2.0-1"))});

    const auto same = root.package(package_with("tool", {"usr/bin/tool"}, "2.0-1"));
    const auto refused = InstallTransaction::plan(root.install_options({same}));
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code() == ErrorCode::PackageAlreadyInstalled);

    auto options = root.install_options({same});
    options.reinstall = true;
    const auto reinstall = InstallTransaction::plan(options);
    REQUIRE(reinstall);
    CHECK(reinstall->items()[0].action == TransactionAction::Reinstall);
}

TEST_CASE("an older version needs --downgrade", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"usr/bin/tool"}, "2.0-1"))});
    const auto older = root.package(package_with("tool", {"usr/bin/tool"}, "1.0-1"));

    const auto refused = InstallTransaction::plan(root.install_options({older}));
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code() == ErrorCode::PackageOlderThanInstalled);

    auto options = root.install_options({older});
    options.downgrade = true;
    auto planned = InstallTransaction::plan(options);
    REQUIRE(planned);
    CHECK(planned->items()[0].action == TransactionAction::Downgrade);
    REQUIRE(planned->execute());
    CHECK(root.read("usr/bin/tool") == "tool 1.0-1");
}

TEST_CASE("missing dependencies are problems unless --break-deps (D38)", "[integration]") {
    const TestRoot root;
    TestPackage app = package_with("app", {"usr/bin/app"});
    app.info_lines = {"depend = lib>=2"};
    const auto file = root.package(app);

    auto planned = InstallTransaction::plan(root.install_options({file}));
    REQUIRE(planned);
    CHECK(codes_of(planned->problems()) == std::vector{ErrorCode::UnsatisfiedDependency});
    const auto refused = planned->execute();
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code() == ErrorCode::TransactionHasProblems);
    CHECK_FALSE(root.exists("usr/bin/app"));
}

TEST_CASE("--break-deps lets a package with missing dependencies in (D38)", "[integration]") {
    const TestRoot root;
    TestPackage app = package_with("app", {"usr/bin/app"});
    app.info_lines = {"depend = lib>=2"};
    auto options = root.install_options({root.package(app)});
    options.break_deps = true;
    auto planned = InstallTransaction::plan(options);
    REQUIRE(planned);
    CHECK(planned->problems().empty());
    REQUIRE(planned->execute());
}

TEST_CASE("dependencies are met by packages of the same transaction, in order (D116)",
          "[integration]") {
    const TestRoot root;
    TestPackage app = package_with("app", {"usr/bin/app"});
    app.info_lines = {"depend = so:liblib.so.1"};
    TestPackage lib = package_with("lib", {"usr/lib/liblib.so.1"}, "2.0-1");
    lib.info_lines = {"provide = so:liblib.so.1"};

    auto planned =
        InstallTransaction::plan(root.install_options({root.package(app), root.package(lib)}));
    REQUIRE(planned);
    CHECK(planned->problems().empty());
    REQUIRE(planned->items().size() == 2);
    CHECK(planned->items()[0].name == "lib");
    CHECK(planned->items()[1].name == "app");
}

TEST_CASE("an upgrade that breaks an installed package is a problem (D107)", "[integration]") {
    const TestRoot root;
    TestPackage lib = package_with("lib", {"usr/lib/liblib.so.1"});
    lib.info_lines = {"provide = so:liblib.so.1"};
    TestPackage app = package_with("app", {"usr/bin/app"});
    app.info_lines = {"depend = so:liblib.so.1"};
    root.install({root.package(lib), root.package(app)});

    const auto newer = root.package(package_with("lib", {"usr/lib/liblib.so.2"}, "2.0-1"));
    auto planned = InstallTransaction::plan(root.install_options({newer}));
    REQUIRE(planned);
    CHECK(codes_of(planned->problems()) == std::vector{ErrorCode::BrokenDependency});
}

TEST_CASE("a dependency already broken does not block other installations (D107)",
          "[integration]") {
    const TestRoot root;
    TestPackage app = package_with("app", {"usr/bin/app"});
    app.info_lines = {"depend = missing"};
    auto options = root.install_options({root.package(app)});
    options.break_deps = true;
    REQUIRE(InstallTransaction::plan(options)->execute());

    const auto other = InstallTransaction::plan(
        root.install_options({root.package(package_with("other", {"usr/bin/other"}))}));
    REQUIRE(other);
    CHECK(other->problems().empty());
}

TEST_CASE("declared conflicts are problems even with --break-deps (D108)", "[integration]") {
    const TestRoot root;
    TestPackage bash = package_with("bash", {"usr/bin/bash"});
    bash.info_lines = {"provide = sh", "conflict = sh"};
    root.install({root.package(bash)});

    TestPackage dash = package_with("dash", {"usr/bin/dash"});
    dash.info_lines = {"provide = sh", "conflict = sh"};
    auto options = root.install_options({root.package(dash)});
    options.break_deps = true;
    auto planned = InstallTransaction::plan(options);
    REQUIRE(planned);
    REQUIRE_FALSE(planned->problems().empty());
    CHECK(planned->problems()[0].code() == ErrorCode::PackageConflict);
}

TEST_CASE("file conflicts are problems (D52)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("first", {"usr/bin/shared"}))});
    root.write("usr/bin/stray", "left by hand");

    auto planned = InstallTransaction::plan(root.install_options(
        {root.package(package_with("second", {"usr/bin/shared", "usr/bin/stray"}))}));
    REQUIRE(planned);
    CHECK(codes_of(planned->problems()) ==
          std::vector{ErrorCode::FileOwnedByPackage, ErrorCode::FileExistsOnDisk});
}

TEST_CASE("a file can move between packages in one transaction (D109)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("old", {"usr/bin/moved", "usr/bin/old"}))});

    auto planned = InstallTransaction::plan(
        root.install_options({root.package(package_with("old", {"usr/bin/old"}, "2.0-1")),
                              root.package(package_with("new", {"usr/bin/moved"}))}));
    REQUIRE(planned);
    CHECK(planned->problems().empty());
    REQUIRE(planned->execute());
    CHECK(root.read("usr/bin/moved") == "new 1.0-1");
    REQUIRE(find_installed(root, "new"));
}

TEST_CASE("a symlink where the package has a directory is a conflict (D110)", "[integration]") {
    const TestRoot root;
    std::filesystem::create_directories(root.path() / "usr" / "real");
    std::filesystem::create_directory_symlink("real", root.path() / "usr" / "lib");

    auto planned = InstallTransaction::plan(
        root.install_options({root.package(package_with("lib", {"usr/lib/liba.so"}))}));
    REQUIRE(planned);
    CHECK(std::ranges::contains(codes_of(planned->problems()), ErrorCode::FileTypeMismatch));
}

TEST_CASE("a directory swapped for a symlink after the plan is never written through (V-001)",
          "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("svc", {"var/lib/svc/old"}))});
    const kpb::tests::TemporaryDirectory target;

    auto planned = InstallTransaction::plan(root.install_options({root.package(
        package_with("svc", {"var/lib/svc/old", "var/lib/svc/data/svc.conf"}, "2.0-1"))}));
    REQUIRE(planned);
    REQUIRE(planned->problems().empty());
    // While the administrator reads the plan, the service account plants a link.
    std::filesystem::create_directory_symlink(target.path(), root.path() / "var/lib/svc/data");

    const auto result = planned->execute();
    REQUIRE_FALSE(result);
    CHECK(result.error().code() == ErrorCode::FileTypeMismatch);
    CHECK(std::filesystem::is_empty(target.path()));
}

TEST_CASE("backup files follow the backup table (D53, D113)", "[integration]") {
    const TestRoot root;
    root.write("etc/tool.conf", "administrator's version");

    {
        TestPackage first = package_with("tool", {"etc/tool.conf"});
        first.info_lines = {"backup = etc/tool.conf"};
        auto planned = InstallTransaction::plan(root.install_options({root.package(first)}));
        REQUIRE(planned);
        CHECK(planned->problems().empty()); // a backup path on disk is no conflict
        auto result = planned->execute();
        REQUIRE(result);
        CHECK(root.read("etc/tool.conf") == "administrator's version");
        CHECK(root.read("etc/tool.conf.kpbnew") == "tool 1.0-1");
        CHECK(has_warning(result->warnings, WarningCode::BackupSavedAsNew));
    }

    // The recorded hash is the package's (D54), so the file on disk counts as
    // modified, and a new version goes to .kpbnew again.
    TestPackage second = package_with("tool", {"etc/tool.conf"}, "2.0-1");
    second.info_lines = {"backup = etc/tool.conf"};
    root.install({root.package(second)});
    CHECK(root.read("etc/tool.conf") == "administrator's version");
    CHECK(root.read("etc/tool.conf.kpbnew") == "tool 2.0-1");
}

TEST_CASE("an unmodified backup file is upgraded", "[integration]") {
    const TestRoot root;
    TestPackage first = package_with("tool", {"etc/tool.conf"});
    first.info_lines = {"backup = etc/tool.conf"};
    root.install({root.package(first)});

    TestPackage second = package_with("tool", {"etc/tool.conf"}, "2.0-1");
    second.info_lines = {"backup = etc/tool.conf"};
    root.install({root.package(second)});
    CHECK(root.read("etc/tool.conf") == "tool 2.0-1");
    CHECK_FALSE(root.exists("etc/tool.conf.kpbnew"));
}

TEST_CASE("owners come from sysusers.d of the transaction (D15)", "[integration]") {
    const TestRoot root;
    root.require_system_ids();
    TestPackage package = package_with("daemon", {"usr/lib/sysusers.d/daemon.conf"});
    package.payload.back().content = "u daemon - \"Daemon\" /var/lib/daemon\n";
    for (TestEntry& parent : parents_of("var/lib/daemon")) {
        package.payload.push_back(std::move(parent));
    }
    package.payload.push_back(directory_entry("var/lib/daemon", 0700));
    package.payload.back().owner = "daemon";
    package.payload.back().group = "daemon";
    package.payload.push_back(
        kpb::tests::owned_file_entry("var/lib/daemon/state", "x", "daemon", "daemon", 0600));

    root.install({root.package(package)});
    CHECK(root.read("etc/passwd").starts_with("daemon:x:"));
    struct stat status{};
    REQUIRE(::lstat((root.path() / "var/lib/daemon/state").c_str(), &status) == 0);
    CHECK(status.st_uid != 0);
    CHECK(installed(root, "daemon").files.back().uid == status.st_uid);
}

TEST_CASE("an owner that does not exist is a problem (D15)", "[integration]") {
    const TestRoot root;
    TestPackage package = package_with("daemon", {});
    package.payload = {directory_entry("srv"),
                       kpb::tests::owned_file_entry("srv/data", "x", "nobody", "root")};
    auto planned = InstallTransaction::plan(root.install_options({root.package(package)}));
    REQUIRE(planned);
    CHECK(codes_of(planned->problems()) == std::vector{ErrorCode::UnknownUser});
}

TEST_CASE("two packages with the same name are refused (D106)", "[integration]") {
    const TestRoot root;
    const auto first = root.package(package_with("tool", {"usr/bin/tool"}));
    const auto second = root.package(package_with("tool", {"usr/bin/tool"}, "2.0-1"));
    auto planned = InstallTransaction::plan(root.install_options({first, second}));
    REQUIRE_FALSE(planned);
    CHECK(planned.error().code() == ErrorCode::TransactionDuplicatePackage);
}

TEST_CASE("the lock is held from plan to destruction", "[integration]") {
    const TestRoot root;
    auto planned = InstallTransaction::plan(
        root.install_options({root.package(package_with("tool", {"usr/bin/tool"}))}));
    REQUIRE(planned);
    const auto busy =
        kpb::db::TransactionLock::acquire(kpb::tests::prepared_database_directory(root.path()));
    REQUIRE_FALSE(busy);
    CHECK(busy.error().code() == ErrorCode::LockBusy);
}

namespace {

/// Leaves a transaction marked running, as a crash would.
void interrupt_a_transaction(const TestRoot& root) {
    auto lock =
        kpb::db::TransactionLock::acquire(kpb::tests::prepared_database_directory(root.path()))
            .value();
    auto database = kpb::db::Database::open_for_writing(
                        kpb::tests::prepared_database_directory(root.path()), lock)
                        .value();
    kpb::db::TransactionLog log(database);
    REQUIRE(log.begin("kpb install crashed", false, {}, 1));
}

} // namespace

TEST_CASE("an interrupted transaction is reported once and marked failed (D118)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"usr/bin/tool"}))});
    interrupt_a_transaction(root);

    const auto file = root.package(package_with("other", {"usr/bin/other"}));
    {
        const auto first = InstallTransaction::plan(root.install_options({file}));
        REQUIRE(first);
        CHECK(has_warning(first->warnings(), WarningCode::InterruptedTransaction));
    }
    const auto second = InstallTransaction::plan(root.install_options({file}));
    REQUIRE(second);
    CHECK_FALSE(has_warning(second->warnings(), WarningCode::InterruptedTransaction));
}

TEST_CASE("without bash in the root, .INSTALL is skipped with a warning (D115)", "[integration]") {
    const TestRoot root;
    TestPackage package = package_with("tool", {"usr/bin/tool"});
    package.install_script = "post_install() { :; }\n";
    auto planned = InstallTransaction::plan(root.install_options({root.package(package)}));
    REQUIRE(planned);
    const auto result = planned->execute();
    REQUIRE(result);
    CHECK(has_warning(result->warnings, WarningCode::InstallScriptSkipped));
}

TEST_CASE(".INSTALL functions and hooks run in the root (D115)", "[integration]") {
    const TestRoot root;
    root.provide_bash();

    TestPackage package = package_with("tool", {"usr/bin/tool"});
    package.install_script = "pre_install() { echo \"pre $1\" > /pre; }\n"
                             "post_install() { echo \"post $1\" > /post; }\n";
    const std::string hook =
        "[Trigger]\nType = Path\nOperation = Install\nTarget = usr/bin/*\n"
        "[Action]\nWhen = PostTransaction\n"
        "Exec = /usr/bin/bash -c \"while read -r t; do echo $t; done > /hook\"\n"
        "NeedsTargets\n";
    for (TestEntry& parent : parents_of("usr/share/kpb/hooks/tool.hook")) {
        if (std::ranges::find(package.payload, parent.path, &TestEntry::path) ==
            package.payload.end()) {
            package.payload.push_back(std::move(parent));
        }
    }
    package.payload.push_back(file_entry("usr/share/kpb/hooks/tool.hook", hook));

    root.install({root.package(package)});
    CHECK(root.read("pre") == "pre 1.0-1\n");
    CHECK(root.read("post") == "post 1.0-1\n");
    // The hook arrived in this transaction and still ran (docs/spec/hooks.md).
    CHECK(root.read("hook") == "usr/bin/tool\n");
}

TEST_CASE("a failing pre_install stops the transaction and marks it failed (D17)",
          "[integration]") {
    const TestRoot root;
    root.provide_bash();
    TestPackage package = package_with("tool", {"usr/bin/tool"});
    package.install_script = "pre_install() { return 1; }\n";

    auto planned = InstallTransaction::plan(root.install_options({root.package(package)}));
    REQUIRE(planned);
    const auto result = planned->execute();
    REQUIRE_FALSE(result);
    CHECK(result.error().code() == ErrorCode::InstallScriptFailed);
    CHECK_FALSE(root.exists("usr/bin/tool"));
}

TEST_CASE("the installer refuses forbidden paths, wherever the package was made (D186)",
          "[integration]") {
    const TestRoot root;
    const auto planned = InstallTransaction::plan(
        root.install_options({root.package(package_with("homepkg", {"home/alice/.bashrc"}))}));
    REQUIRE_FALSE(planned);
    CHECK(planned.error().code() == ErrorCode::PackageForbiddenPath);
}

TEST_CASE("the installer refuses a backup that is not a regular file (D50, D186)",
          "[integration]") {
    const TestRoot root;
    TestPackage package = package_with("backupsym", {"etc/other"});
    package.payload.push_back(symlink_entry("etc/app.conf", "/dev/null"));
    package.info_lines = {"backup = etc/app.conf"};
    root.write("etc/app.conf", "admin settings");
    const auto planned = InstallTransaction::plan(root.install_options({root.package(package)}));
    REQUIRE_FALSE(planned);
    CHECK(planned.error().code() == ErrorCode::PackageInvalidBackup);
    CHECK(root.read("etc/app.conf") == "admin settings");
}

TEST_CASE("the plan lists every privileged file (D186)", "[integration]") {
    const TestRoot root;
    TestPackage package = package_with("tool", {"usr/bin/tool"});
    package.payload.push_back(file_entry("usr/bin/rootsh", "#!/bin/sh\n", 04755));
    const auto planned = InstallTransaction::plan(root.install_options({root.package(package)}));
    REQUIRE(planned);
    const auto privileged = planned->privileged_files();
    REQUIRE(privileged.size() == 1);
    CHECK(privileged[0].path == "usr/bin/rootsh");
    CHECK(privileged[0].setuid_owner == "root");
    CHECK_FALSE(privileged[0].setgid_group);
}

TEST_CASE("a <path>.kpb-tmp on disk is a conflict (D192)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("other", {"usr/bin/other"}))});
    root.write("usr/bin/tool.kpb-tmp", "admin data");
    const auto planned = InstallTransaction::plan(
        root.install_options({root.package(package_with("tool", {"usr/bin/tool"}))}));
    REQUIRE(planned);
    REQUIRE(planned->problems().size() == 1);
    CHECK(planned->problems()[0].code() == ErrorCode::FileExistsOnDisk);
    CHECK(planned->problems()[0].params().front() == "usr/bin/tool.kpb-tmp");
    CHECK(root.read("usr/bin/tool.kpb-tmp") == "admin data");
}

TEST_CASE("what a failed transaction left as .kpb-tmp is replaced (D192)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("other", {"usr/bin/other"}))});
    root.write("usr/bin/tool.kpb-tmp", "half written");
    interrupt_a_transaction(root);
    root.install({root.package(package_with("tool", {"usr/bin/tool"}))});
    CHECK(root.exists("usr/bin/tool"));
    CHECK_FALSE(root.exists("usr/bin/tool.kpb-tmp"));
}

TEST_CASE("setuid and setgid reach the installed file (D200)", "[integration]") {
    const TestRoot root;
    TestPackage package = package_with("tool", {"usr/bin/tool"});
    package.payload.push_back(file_entry("usr/bin/rootsh", "#!/bin/sh\n", 06755));
    root.install({root.package(package)});
    struct stat status{};
    REQUIRE(::stat((root.path() / "usr/bin/rootsh").c_str(), &status) == 0);
    CHECK((status.st_mode & 07777U) == 06755U);
    CHECK_FALSE(root.exists("usr/bin/rootsh.kpb-tmp"));
}

TEST_CASE("capabilities reach the installed file (D200)", "[integration]") {
    const TestRoot root;
    TestPackage package = package_with("ping", {"usr/bin/tool"});
    TestEntry ping = file_entry("usr/bin/ping", "ping", 0755);
    ping.caps = "cap_net_raw=ep";
    package.payload.push_back(ping);
    root.install({root.package(package)});
    const std::string installed = (root.path() / "usr/bin/ping").string();
    CHECK(::getxattr(installed.c_str(), "security.capability", nullptr, 0) > 0);
}

TEST_CASE("a setuid file under a directory of another owner is refused (D205)", "[integration]") {
    const TestRoot root;
    // On disk, srv/app already belongs to a service account; the package says root.
    std::filesystem::create_directories(root.path() / "srv/app");
    REQUIRE(::chown((root.path() / "srv/app").c_str(), 1000, 1000) == 0);
    TestPackage package = package_with("helper", {"srv/app/other"});
    package.payload.push_back(file_entry("srv/app/helper", "#!/bin/sh\n", 04755));

    const auto planned = InstallTransaction::plan(root.install_options({root.package(package)}));
    REQUIRE(planned);
    REQUIRE(planned->problems().size() == 1);
    CHECK(planned->problems()[0].code() == ErrorCode::PackagePrivilegedFileUnsafe);
    CHECK(planned->problems()[0].params() == std::vector<std::string>{"srv/app/helper", "srv/app"});
}

TEST_CASE("a package with a setuid file in a service directory is refused (D205)",
          "[integration]") {
    const TestRoot root;
    TestPackage package;
    package.name = "suidsvc";
    package.payload = {kpb::tests::owned_file_entry("srv/app/helper", "x", "root", "root", 04755)};
    for (TestEntry parent : parents_of("srv/app/helper")) {
        if (parent.path == "srv/app") {
            parent.owner = "daemon";
            parent.group = "daemon";
        }
        package.payload.push_back(parent);
    }
    // Refused while the package is read, before any account is looked up.
    const auto planned = InstallTransaction::plan(root.install_options({root.package(package)}));
    REQUIRE_FALSE(planned);
    CHECK(planned.error().code() == ErrorCode::PackagePrivilegedFileUnsafe);
}

namespace {

/// A package that declares srv/app as a directory of the daemon account.
TestPackage service_directory_package() {
    TestPackage package;
    package.name = "svcdir";
    for (TestEntry parent : parents_of("srv/app/data")) {
        if (parent.path == "srv/app") {
            parent.owner = "daemon";
            parent.group = "daemon";
        }
        package.payload.push_back(parent);
    }
    package.payload.push_back(file_entry("srv/app/data", "x"));
    return package;
}

bool has_problem(const InstallTransaction& transaction, ErrorCode code) {
    return std::ranges::any_of(transaction.problems(),
                               [&](const kpb::core::Error& error) { return error.code() == code; });
}

} // namespace

TEST_CASE("a setuid file under a directory another package of the transaction gives away is "
          "refused in any order (D206)",
          "[integration]") {
    const TestRoot root;
    TestPackage helper = package_with("helper", {"srv/app/other"});
    helper.payload.push_back(
        kpb::tests::owned_file_entry("srv/app/helper", "x", "root", "root", 04755));
    const auto helper_file = root.package(helper);
    const auto service_file = root.package(service_directory_package());

    for (const auto& order :
         {std::vector{service_file, helper_file}, std::vector{helper_file, service_file}}) {
        const auto planned = InstallTransaction::plan(root.install_options(order));
        REQUIRE(planned);
        CHECK(has_problem(*planned, ErrorCode::PackagePrivilegedFileUnsafe));
    }
    CHECK_FALSE(std::filesystem::exists(root.path() / "srv/app"));
}
