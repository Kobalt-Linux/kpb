// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/remove_transaction.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "db/database.hpp"
#include "db/database_paths.hpp"
#include "db/package_store.hpp"
#include "temporary_directory.hpp"
#include "test_root.hpp"

using kpb::core::ErrorCode;
using kpb::core::WarningCode;
using kpb::tests::file_entry;
using kpb::tests::parents_of;
using kpb::tests::TestEntry;
using kpb::tests::TestPackage;
using kpb::tests::TestRoot;
using kpb::transaction::RemoveTransaction;

namespace {

TestPackage package_with(const std::string& name, const std::vector<std::string>& paths) {
    TestPackage package;
    package.name = name;
    for (const std::string& path : paths) {
        for (TestEntry& parent : parents_of(path)) {
            if (std::ranges::find(package.payload, parent.path, &TestEntry::path) ==
                package.payload.end()) {
                package.payload.push_back(std::move(parent));
            }
        }
        package.payload.push_back(file_entry(path, name));
    }
    return package;
}

bool is_installed(const TestRoot& root, const std::string& name) {
    auto database = kpb::db::Database::open_read_only_in(root.path()).value();
    kpb::db::PackageStore store(database);
    return store.find(name).value().has_value();
}

} // namespace

TEST_CASE("removal deletes files and directories no one else uses (D45)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"usr/bin/tool", "usr/share/tool/data"})),
                  root.package(package_with("other", {"usr/bin/other"}))});

    root.remove({"tool"});
    CHECK_FALSE(root.exists("usr/bin/tool"));
    CHECK_FALSE(root.exists("usr/share/tool"));
    CHECK_FALSE(root.exists("usr/share"));
    CHECK(root.exists("usr/bin/other")); // usr/bin is still referenced
    CHECK_FALSE(is_installed(root, "tool"));
    CHECK(is_installed(root, "other"));
}

TEST_CASE("a directory with foreign files stays", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"opt/tool/bin"}))});
    root.write("opt/tool/local-notes", "mine");
    root.remove({"tool"});
    CHECK(root.exists("opt/tool/local-notes"));
}

TEST_CASE("removing a dependency is a problem unless --break-deps (D107)", "[integration]") {
    const TestRoot root;
    TestPackage app = package_with("app", {"usr/bin/app"});
    app.info_lines = {"depend = lib"};
    root.install({root.package(package_with("lib", {"usr/lib/liblib.so"})), root.package(app)});

    auto planned = RemoveTransaction::plan(root.remove_options({"lib"}));
    REQUIRE(planned);
    REQUIRE(planned->problems().size() == 1);
    CHECK(planned->problems()[0].code() == ErrorCode::BrokenDependency);
    CHECK(planned->problems()[0].params() == std::vector<std::string>{"app", "lib"});
}

TEST_CASE("removing a package together with its dependents is fine, dependents first",
          "[integration]") {
    const TestRoot root;
    TestPackage app = package_with("app", {"usr/bin/app"});
    app.info_lines = {"depend = lib"};
    root.install({root.package(package_with("lib", {"usr/lib/liblib.so"})), root.package(app)});

    auto planned = RemoveTransaction::plan(root.remove_options({"lib", "app"}));
    REQUIRE(planned);
    CHECK(planned->problems().empty());
    REQUIRE(planned->items().size() == 2);
    CHECK(planned->items()[0].name == "app");
    REQUIRE(planned->execute());
}

TEST_CASE("a modified backup file is kept as .kpbsave", "[integration]") {
    const TestRoot root;
    TestPackage tool = package_with("tool", {"etc/tool.conf"});
    tool.info_lines = {"backup = etc/tool.conf"};
    root.install({root.package(tool)});
    root.write("etc/tool.conf", "edited");

    auto planned = RemoveTransaction::plan(root.remove_options({"tool"}));
    REQUIRE(planned);
    const auto result = planned->execute();
    REQUIRE(result);
    CHECK(root.read("etc/tool.conf.kpbsave") == "edited");
    CHECK_FALSE(root.exists("etc/tool.conf"));
    CHECK(std::ranges::any_of(result->warnings, [](const auto& warning) {
        return warning.code() == WarningCode::BackupSavedAsSave;
    }));
}

TEST_CASE("a file already gone is ignored (D117)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"usr/bin/tool"}))});
    std::filesystem::remove(root.path() / "usr/bin/tool");
    root.remove({"tool"});
    CHECK_FALSE(is_installed(root, "tool"));
}

TEST_CASE("unknown or repeated names are refused", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"usr/bin/tool"}))});

    const auto unknown = RemoveTransaction::plan(root.remove_options({"nothing"}));
    REQUIRE_FALSE(unknown);
    CHECK(unknown.error().code() == ErrorCode::PackageNotFound);

    const auto repeated = RemoveTransaction::plan(root.remove_options({"tool", "tool"}));
    REQUIRE_FALSE(repeated);
    CHECK(repeated.error().code() == ErrorCode::TransactionDuplicatePackage);
}

TEST_CASE("a removal never deletes through a symlinked directory (V-001)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("svc", {"var/lib/svc/data/svc.conf"}))});
    const kpb::tests::TemporaryDirectory target;
    std::ofstream(target.path() / "svc.conf") << "not the package's";
    std::filesystem::remove_all(root.path() / "var/lib/svc/data");
    std::filesystem::create_directory_symlink(target.path(), root.path() / "var/lib/svc/data");

    auto planned = RemoveTransaction::plan(root.remove_options({"svc"}));
    REQUIRE(planned);
    const auto result = planned->execute();
    REQUIRE(result);
    // The file is left where the symlink leads, and the removal goes on (D191).
    REQUIRE(result->warnings.size() == 1);
    CHECK(result->warnings[0].code() == WarningCode::FileNotRemoved);
    CHECK(result->warnings[0].params().front() == "var/lib/svc/data/svc.conf");
    CHECK(std::filesystem::exists(target.path() / "svc.conf"));
    CHECK_FALSE(is_installed(root, "svc"));
}

TEST_CASE("a file that cannot be removed is left with a warning (D191)", "[integration]") {
    const TestRoot root;
    root.install({root.package(package_with("tool", {"usr/bin/tool", "usr/bin/other"}))});
    // A directory where the file was: unlink() fails with EISDIR.
    std::filesystem::remove(root.path() / "usr/bin/tool");
    std::filesystem::create_directory(root.path() / "usr/bin/tool");

    auto planned = RemoveTransaction::plan(root.remove_options({"tool"}));
    REQUIRE(planned);
    const auto result = planned->execute();
    REQUIRE(result);
    REQUIRE(result->warnings.size() == 1);
    CHECK(result->warnings[0].code() == WarningCode::FileNotRemoved);
    CHECK_FALSE(root.exists("usr/bin/other"));
    CHECK_FALSE(is_installed(root, "tool"));
}
