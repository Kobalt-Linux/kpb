// SPDX-License-Identifier: GPL-3.0-or-later
#include "process/process_runner.hpp"

#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <unistd.h>

#include "temporary_directory.hpp"

using kpb::core::ErrorCode;
using kpb::process::ProcessOptions;
using kpb::process::run_process;

namespace {

std::string read(const std::filesystem::path& file) {
    std::ifstream stream(file);
    std::ostringstream contents;
    contents << stream.rdbuf();
    return contents.str();
}

ProcessOptions shell(std::span<const std::string> arguments) {
    ProcessOptions options;
    options.arguments = arguments;
    return options;
}

} // namespace

TEST_CASE("standard input is fed to the program", "[process]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::string out = (directory.path() / "out").string();
    const std::array<std::string, 3> command = {
        "/bin/sh", "-c", "while read -r line; do echo \"$line\"; done > '" + out + "'"};
    ProcessOptions options = shell(command);
    options.standard_input = "a\nb\n";
    REQUIRE(run_process(options));
    CHECK(read(out) == "a\nb\n");
}

TEST_CASE("the environment is exactly the one given", "[process]") {
    const std::array<std::string, 3> command = {"/bin/sh", "-c",
                                                R"(test -z "$HOME" && test "$KPB_TEST" = yes)"};
    const std::array<std::string, 1> environment = {"KPB_TEST=yes"};
    ProcessOptions options = shell(command);
    options.environment = environment;
    CHECK(run_process(options));
}

TEST_CASE("the working directory is set", "[process]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::array<std::string, 3> command = {"/bin/sh", "-c", "pwd > here"};
    ProcessOptions options = shell(command);
    options.working_directory = directory.path();
    REQUIRE(run_process(options));
    CHECK(read(directory.path() / "here") ==
          std::filesystem::canonical(directory.path()).string() + "\n");
}

TEST_CASE("a program that exits without reading does not hurt the caller", "[process]") {
    const std::array<std::string, 3> command = {"/bin/sh", "-c", "exit 0"};
    ProcessOptions options = shell(command);
    const std::string large(std::size_t{1024} * 1024, 'x');
    options.standard_input = large;
    CHECK(run_process(options));
}

TEST_CASE("failures are reported by kind", "[process]") {
    const std::array<std::string, 3> failing = {"/bin/sh", "-c", "exit 4"};
    CHECK(run_process(shell(failing)).error().code() == ErrorCode::ProcessFailed);

    const std::array<std::string, 1> missing = {"/kpb/no/such/program"};
    CHECK(run_process(shell(missing)).error().code() == ErrorCode::ProcessStartFailed);
}

TEST_CASE("a chroot without privileges cannot start", "[process]") {
    if (::geteuid() == 0) {
        SKIP("running as root: the chroot would succeed");
    }
    const kpb::tests::TemporaryDirectory root;
    const std::array<std::string, 1> command = {"/bin/true"};
    ProcessOptions options = shell(command);
    options.root = root.path();
    CHECK(run_process(options).error().code() == ErrorCode::ProcessStartFailed);
}

TEST_CASE("standard output can be collected", "[process]") {
    const std::array<std::string, 3> command = {"/bin/sh", "-c", R"(printf 'a\0b'; echo x >&2)"};
    const auto output = kpb::process::run_process_for_output(shell(command));
    REQUIRE(output);
    CHECK(*output == std::string("a\0b", 3));
}

TEST_CASE("collecting output still reports a failing program", "[process]") {
    const std::array<std::string, 3> command = {"/bin/sh", "-c", "echo partial; exit 4"};
    const auto output = kpb::process::run_process_for_output(shell(command));
    REQUIRE_FALSE(output);
    CHECK(output.error().code() == ErrorCode::ProcessFailed);
}

TEST_CASE("output and errors go to the log and the listener as they arrive (D132)", "[process]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::filesystem::path log = directory.path() / "build.log";
    std::FILE* file = std::fopen(log.c_str(), "w");
    REQUIRE(file != nullptr);

    const std::array<std::string, 3> command = {"/bin/sh", "-c", "echo out; echo err >&2"};
    std::string heard;
    ProcessOptions options = shell(command);
    options.output_copy = kpb::process::OutputCopy{
        .log_file = ::fileno(file), .listener = [&](std::string_view data) { heard += data; }};
    CHECK(run_process(options));
    std::fclose(file);
    CHECK(read(log) == "out\nerr\n");
    CHECK(heard == "out\nerr\n");
}

TEST_CASE("with collected output, only errors go to the log", "[process]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::filesystem::path log = directory.path() / "build.log";
    std::FILE* file = std::fopen(log.c_str(), "w");
    REQUIRE(file != nullptr);

    const std::array<std::string, 3> command = {"/bin/sh", "-c",
                                                "echo data; echo err >&2; echo more"};
    ProcessOptions options = shell(command);
    options.output_copy = kpb::process::OutputCopy{.log_file = ::fileno(file), .listener = {}};
    const auto output = kpb::process::run_process_for_output(options);
    std::fclose(file);
    REQUIRE(output);
    CHECK(*output == "data\nmore\n");
    CHECK(read(log) == "err\n");
}

TEST_CASE("a detached program reads /dev/null and has its own session (D184)", "[process]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::string out = (directory.path() / "out").string();
    const std::array<std::string, 3> command = {"/bin/sh", "-c",
                                                "readlink /proc/self/fd/0 > '" + out +
                                                    "'; ps -o sid= -p $$ >> '" + out +
                                                    "'; echo $$ >> '" + out + "'"};
    ProcessOptions options = shell(command);
    options.detached = true;
    REQUIRE(run_process(options));
    std::istringstream lines(read(out));
    std::string input;
    std::string session;
    std::string pid;
    lines >> input >> session >> pid;
    CHECK(input == "/dev/null");
    CHECK(session == pid);
}

TEST_CASE("what a detached program leaves in its group is killed (D184)", "[process]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::filesystem::path marker = directory.path() / "survived";
    const std::array<std::string, 3> command = {
        "/bin/sh", "-c", "(sleep 1; touch '" + marker.string() + "') >/dev/null 2>&1 &"};
    ProcessOptions options = shell(command);
    options.detached = true;
    REQUIRE(run_process(options));
    ::sleep(2);
    CHECK_FALSE(std::filesystem::exists(marker));
}

TEST_CASE("programs inherit only the standard streams (D184)", "[process]") {
    const kpb::tests::TemporaryDirectory directory;
    const std::string out = (directory.path() / "out").string();
    std::ofstream open_file(directory.path() / "held"); // a descriptor of this process
    const std::array<std::string, 3> command = {"/bin/sh", "-c",
                                                "ls /proc/self/fd | wc -l > '" + out + "'"};
    REQUIRE(run_process(shell(command)));
    // 0, 1, 2 and the one ls opens to list the directory.
    CHECK(read(out) == "4\n");
}
