// SPDX-License-Identifier: GPL-3.0-or-later
#include "escaped_output.hpp"

#include <sstream>

#include <catch2/catch_test_macros.hpp>

using kpb::cli::EscapedOutput;

TEST_CASE("build output reaches the terminal escaped (D202)", "[cli]") {
    std::ostringstream terminal;
    EscapedOutput output(terminal);
    output.write("recipe: \x1b]2;TITLE\a\x1b[31mRED\n");
    CHECK(terminal.str() == "recipe: \\x1b]2;TITLE\\x07\\x1b[31mRED\n");
}

TEST_CASE("a character cut between two chunks is written whole", "[cli]") {
    std::ostringstream terminal;
    EscapedOutput output(terminal);
    // "€" is E2 82 AC.
    output.write("price: \xe2\x82");
    CHECK(terminal.str() == "price: ");
    output.write("\xac\n");
    CHECK(terminal.str() == "price: €\n");
}

TEST_CASE("what is left cut at the end is written escaped", "[cli]") {
    std::ostringstream terminal;
    {
        EscapedOutput output(terminal);
        output.write("end\xe2\x82");
    }
    CHECK(terminal.str() == "end\\xe2\\x82");
}
