// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/build_result_codec.hpp"

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::build::BuiltPackage;
using kpb::build::decode_build_result;
using kpb::build::encode_build_result;
using kpb::core::ErrorCode;
using kpb::core::WarningCode;

TEST_CASE("a built package and its warnings survive the trip", "[build]") {
    BuiltPackage built{.file = "/var/tmp/kpb-zlib.x/zlib-1.3.1-1-x86_64.kpkg.tar.zst",
                       .warnings = {}};
    built.warnings.emplace_back(WarningCode::UnprovidedLibrary,
                                std::vector<std::string>{"so:libc.so.6"});
    built.warnings.emplace_back(WarningCode::HardlinkConverted,
                                std::vector<std::string>{"usr/bin/b", ""});

    const auto decoded = decode_build_result(encode_build_result(built));
    REQUIRE(decoded);
    CHECK(decoded->file == built.file);
    REQUIRE(decoded->warnings.size() == 2);
    CHECK(decoded->warnings[0].code() == WarningCode::UnprovidedLibrary);
    CHECK(decoded->warnings[1].params() == std::vector<std::string>{"usr/bin/b", ""});
}

TEST_CASE("an error survives the trip", "[build]") {
    const kpb::core::Expected<BuiltPackage> failed = std::unexpected(
        kpb::core::Error(ErrorCode::BuildMissingDependencies, {"glibc", "cmake>=3"}));
    const auto decoded = decode_build_result(encode_build_result(failed));
    REQUIRE_FALSE(decoded);
    CHECK(decoded.error().code() == ErrorCode::BuildMissingDependencies);
    CHECK(decoded.error().params() == std::vector<std::string>{"glibc", "cmake>=3"});
}

TEST_CASE("bytes from a build process that died halfway are refused", "[build]") {
    const std::string whole = encode_build_result(BuiltPackage{.file = "/p", .warnings = {}});
    CHECK(decode_build_result("").error().code() == ErrorCode::BuildWorkerFailed);
    CHECK(decode_build_result(whole.substr(0, whole.size() - 1)).error().code() ==
          ErrorCode::BuildWorkerFailed);
    CHECK(decode_build_result(whole + "extra").error().code() == ErrorCode::BuildWorkerFailed);
    CHECK(decode_build_result(std::string("maybe\0", 6)).error().code() ==
          ErrorCode::BuildWorkerFailed);
}
