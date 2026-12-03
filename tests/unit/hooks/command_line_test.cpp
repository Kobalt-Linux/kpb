// SPDX-License-Identifier: GPL-3.0-or-later
#include "hooks/command_line.hpp"

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::hooks::split_command_line;
using Arguments = std::vector<std::string>;

TEST_CASE("blanks separate arguments", "[hooks]") {
    CHECK(split_command_line("/usr/bin/ldconfig") == Arguments{"/usr/bin/ldconfig"});
    CHECK(split_command_line("  /bin/a   -x\t-y ") == Arguments{"/bin/a", "-x", "-y"});
}

TEST_CASE("quotes group an argument (D101)", "[hooks]") {
    CHECK(split_command_line(R"(/usr/bin/fc-cache -s "/usr/share/my fonts")") ==
          Arguments{"/usr/bin/fc-cache", "-s", "/usr/share/my fonts"});
    CHECK(split_command_line("/bin/a 'it\"s' \"\"") == Arguments{"/bin/a", "it\"s", ""});
    CHECK(split_command_line("/bin/a pre'fix suf'fix") == Arguments{"/bin/a", "prefix suffix"});
}

TEST_CASE("nothing is expanded", "[hooks]") {
    CHECK(split_command_line("/bin/a $HOME * ~") == Arguments{"/bin/a", "$HOME", "*", "~"});
}

TEST_CASE("an unterminated quote is refused", "[hooks]") {
    CHECK_FALSE(split_command_line("/bin/a \"open"));
}
