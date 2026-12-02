// SPDX-License-Identifier: GPL-3.0-or-later
#include "process/command.hpp"

#include <array>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::core::ErrorCode;
using kpb::process::run_command;

TEST_CASE("a successful command returns nothing", "[process]") {
    const std::array<std::string, 1> command = {"true"};
    CHECK(run_command(command));
}

TEST_CASE("a non-zero exit status is reported with its value", "[process]") {
    const std::array<std::string, 3> command = {"sh", "-c", "exit 3"};
    const auto result = run_command(command);
    REQUIRE_FALSE(result);
    CHECK(result.error().code() == ErrorCode::ProcessFailed);
    CHECK(result.error().params() == std::vector<std::string>{"sh", "3"});
}

TEST_CASE("a command killed by a signal is reported as such", "[process]") {
    const std::array<std::string, 3> command = {"sh", "-c", "kill -9 $$"};
    const auto result = run_command(command);
    REQUIRE_FALSE(result);
    CHECK(result.error().code() == ErrorCode::ProcessKilled);
    CHECK(result.error().params() == std::vector<std::string>{"sh", "9"});
}

TEST_CASE("a program that does not exist cannot start", "[process]") {
    const std::array<std::string, 1> command = {"kpb-no-such-program"};
    const auto result = run_command(command);
    REQUIRE_FALSE(result);
    CHECK(result.error().code() == ErrorCode::ProcessStartFailed);
}

TEST_CASE("arguments reach the program untouched, without a shell", "[process]") {
    const std::array<std::string, 4> command = {"sh", "-c", "test \"$1\" = 'a b;c'", "sh"};
    std::vector<std::string> with_argument(command.begin(), command.end());
    with_argument.emplace_back("a b;c");
    CHECK(run_command(with_argument));
}
