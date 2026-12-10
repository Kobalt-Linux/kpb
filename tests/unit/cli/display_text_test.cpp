// SPDX-License-Identifier: GPL-3.0-or-later
#include "display_text.hpp"

#include <catch2/catch_test_macros.hpp>

using kpb::cli::escape_controls;
using kpb::cli::LineBreaks;

TEST_CASE("escape sequences never reach the terminal (D187)", "[cli]") {
    CHECK(escape_controls("\x1b]2;TITLE\a\x1b[2J", LineBreaks::Escaped) ==
          "\\x1b]2;TITLE\\x07\\x1b[2J");
    CHECK(escape_controls("a\x7f"
                          "b",
                          LineBreaks::Escaped) == "a\\x7fb");
    // U+009B, the one-byte CSI of C1, in UTF-8.
    CHECK(escape_controls("x\xc2\x9b"
                          "31m",
                          LineBreaks::Escaped) == "x\\xc2\\x9b31m");
}

TEST_CASE("text without controls is shown as it is", "[cli]") {
    CHECK(escape_controls("/usr/share/doc/café", LineBreaks::Escaped) == "/usr/share/doc/café");
    CHECK(escape_controls("one\ntwo\tthree", LineBreaks::Kept) == "one\ntwo\tthree");
    CHECK(escape_controls("one\ntwo", LineBreaks::Escaped) == "one\\x0atwo");
}

TEST_CASE("error parameters are escaped, line breaks included", "[cli]") {
    const auto error = kpb::cli::displayable(
        kpb::core::Error(kpb::core::ErrorCode::PackageForbiddenEntry, {"usr/\x1b[31mx\ny"}));
    CHECK(error.params().front() == "usr/\\x1b[31mx\\x0ay");
}
