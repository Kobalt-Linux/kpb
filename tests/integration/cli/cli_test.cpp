// SPDX-License-Identifier: GPL-3.0-or-later
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "application.hpp"
#include "test_root.hpp"

using kpb::tests::file_entry;
using kpb::tests::parents_of;
using kpb::tests::TestPackage;
using kpb::tests::TestRoot;

namespace {

/// What one run of kpb printed and returned.
struct Run {
    int status = 0;
    std::string output; ///< Standard output only (D153).
};

/// Runs kpb on `root` with --yes, capturing standard output.
Run kpb_on(const TestRoot& root, std::vector<std::string> arguments) {
    arguments.insert(arguments.begin(), {"kpb", "--root", root.path().string(), "--yes"});
    std::ostringstream captured;
    std::streambuf* original = std::cout.rdbuf(captured.rdbuf());
    const int status = kpb::cli::run_application(arguments);
    std::cout.rdbuf(original);
    return {.status = status, .output = captured.str()};
}

TestPackage tool_package(const std::string& name) {
    TestPackage package;
    package.name = name;
    package.payload = parents_of("usr/bin/" + name);
    package.payload.push_back(file_entry("usr/bin/" + name, name));
    return package;
}

} // namespace

TEST_CASE("kpb installs, shows, marks and removes packages", "[integration]") {
    const TestRoot root;
    const std::string file = root.package(tool_package("tool")).string();

    CHECK(kpb_on(root, {"install", file}).status == 0);
    CHECK(kpb_on(root, {"query"}).output == "tool 1.0-1\n");
    CHECK(kpb_on(root, {"query", "tool"}).output.contains("tool"));
    CHECK(kpb_on(root, {"files", "tool"}).output == "/usr\n/usr/bin\n/usr/bin/tool\n");
    CHECK(kpb_on(root, {"owns", "/usr/bin/tool"}).output.contains("tool 1.0-1"));
    CHECK(kpb_on(root, {"owns", "/usr/bin/none"}).status == 1);

    CHECK(kpb_on(root, {"verify"}).status == 0);
    root.write("usr/bin/tool", "TOOL");
    const Run verified = kpb_on(root, {"verify", "tool"});
    CHECK(verified.status == 1); // D167
    CHECK(verified.output == "tool: /usr/bin/tool: contents differ\n");
    root.write("usr/bin/tool", "tool");

    CHECK(kpb_on(root, {"mark", "--deps", "tool"}).status == 0);
    CHECK(kpb_on(root, {"query", "--deps"}).output == "tool 1.0-1\n");
    CHECK(kpb_on(root, {"query", "--explicit"}).output.empty());
    CHECK(kpb_on(root, {"query", "--orphans"}).output == "tool 1.0-1\n");

    CHECK(kpb_on(root, {"remove", "tool"}).status == 0);
    CHECK(kpb_on(root, {"query"}).output.empty());
    CHECK_FALSE(root.exists("usr/bin/tool"));

    const std::string history = kpb_on(root, {"history"}).output;
    CHECK(history.contains("install  done"));
    CHECK(history.contains("mark  done"));
    CHECK(history.contains("remove  done"));
    CHECK(history.contains("kpb --root"));
}

TEST_CASE("kpb exit statuses (D154)", "[integration]") {
    const TestRoot root;
    TestPackage needy = tool_package("needy");
    needy.info_lines = {"depend = missing"};
    const std::string file = root.package(needy).string();

    CHECK(kpb_on(root, {"install", file}).status == 4);
    CHECK(kpb_on(root, {"install", "zlib"}).status == 1); // names need repositories (D158)
    CHECK(kpb_on(root, {"remove", "ghost"}).status == 1);
    CHECK(kpb_on(root, {"frobnicate"}).status == 2);
    CHECK(kpb_on(root, {"info", file}).output.contains("needy"));
}

TEST_CASE("an error after the confirmation exits with 1, never 4 (D154, D201)", "[integration]") {
    const TestRoot root;
    root.provide_bash();
    TestPackage package;
    package.name = "late";
    package.payload = parents_of("opt/late/tool");
    package.payload.push_back(file_entry("opt/late/tool", "tool"));
    // The plan saw no /opt; by the extraction, a file stands where a directory goes.
    package.install_script = "pre_install() { echo x > /opt; }\n";
    const std::string file = root.package(package).string();

    CHECK(kpb_on(root, {"install", file}).status == 1);
    CHECK(kpb_on(root, {"history"}).output.contains("install  failed"));
}
