// SPDX-License-Identifier: GPL-3.0-or-later
#include <cerrno>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "i18n/error_messages.hpp"
#include "i18n/translation.hpp"
#include "i18n/warning_messages.hpp"

using kpb::core::Error;
using kpb::core::ErrorCode;
using kpb::core::Warning;
using kpb::core::WarningCode;
using kpb::i18n::describe;

TEST_CASE("placeholders are filled by position (D59)", "[i18n]") {
    const std::vector<std::string> params = {"a", "b"};
    CHECK(kpb::i18n::fill("{1} then {0}", params) == "b then a");
    CHECK(kpb::i18n::fill("only {0}", params) == "only a");
}

TEST_CASE("a broken pattern does not throw", "[i18n]") {
    const std::vector<std::string> params = {"x"};
    CHECK(kpb::i18n::fill("bad {", params) == "bad { [x]");
}

TEST_CASE("errors become sentences with their parameters", "[i18n]") {
    CHECK(describe(Error(ErrorCode::PackageNotFound, {"zlib"})) == "package zlib is not installed");
    CHECK(describe(Error(ErrorCode::PackageOlderThanInstalled, {"zlib", "1.3-1", "1.2-1"})) ==
          "zlib 1.2-1 is older than the installed 1.3-1; use --downgrade");
}

TEST_CASE("an errno parameter is shown as its description", "[i18n]") {
    CHECK(describe(Error(ErrorCode::FileOpenFailed, {"/x", std::to_string(ENOENT)})) ==
          std::string("cannot open /x: ") + std::strerror(ENOENT));
}

TEST_CASE("a list error joins every parameter", "[i18n]") {
    CHECK(describe(Error(ErrorCode::BuildMissingDependencies, {"zlib", "so:libz.so.1"})) ==
          "missing build dependencies: zlib, so:libz.so.1");
}

TEST_CASE("every error and warning code has a message", "[i18n]") {
    for (auto code = std::to_underlying(ErrorCode::InvalidEpoch);
         code <= std::to_underlying(ErrorCode::PrivilegeDropFailed); ++code) {
        const std::string text = kpb::i18n::error_message(static_cast<ErrorCode>(code)).text;
        CHECK(text != "unknown error");
    }
    for (auto code = std::to_underlying(WarningCode::HardlinkConverted);
         code <= std::to_underlying(WarningCode::InstallScriptFailed); ++code) {
        const std::string text = kpb::i18n::warning_message(static_cast<WarningCode>(code)).text;
        CHECK(text != "unknown warning");
    }
    // Package paths are relative; the message adds the leading slash (D179).
    CHECK(describe(Warning(WarningCode::BackupSavedAsSave, {"etc/x.conf"})) ==
          "/etc/x.conf was modified and was kept as /etc/x.conf.kpbsave");
}
