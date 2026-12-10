// SPDX-License-Identifier: GPL-3.0-or-later
#include <cstdint>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "db/transaction_item.hpp"
#include "exit_status.hpp"
#include "package_display.hpp"
#include "transaction_summary.hpp"

using kpb::cli::ExitStatus;
using kpb::core::Error;
using kpb::core::ErrorCode;
using kpb::db::TransactionAction;

TEST_CASE("exit statuses follow D154", "[cli]") {
    CHECK(kpb::cli::exit_status_for(Error(ErrorCode::LockBusy)) == ExitStatus::LockBusy);
    CHECK(kpb::cli::exit_status_for(Error(ErrorCode::UnsatisfiedDependency)) ==
          ExitStatus::Refused);
    CHECK(kpb::cli::exit_status_for(Error(ErrorCode::BuildMissingDependencies)) ==
          ExitStatus::Refused);
    CHECK(kpb::cli::exit_status_for(Error(ErrorCode::PackageNotFound)) == ExitStatus::Failure);
}

TEST_CASE("the summary lists each package with its action and versions (D152)", "[cli]") {
    const std::vector<kpb::db::TransactionItem> items = {
        {.action = TransactionAction::Upgrade,
         .name = "zlib",
         .old_version = "1.3-1",
         .new_version = "1.3.1-1",
         .old_reason = {},
         .new_reason = {}},
        {.action = TransactionAction::Install,
         .name = "openssl",
         .old_version = {},
         .new_version = "3.4-1",
         .old_reason = {},
         .new_reason = {}},
        {.action = TransactionAction::Remove,
         .name = "tool",
         .old_version = "2-1",
         .new_version = {},
         .old_reason = {},
         .new_reason = {}},
    };
    CHECK(kpb::cli::summary_lines(items) == std::vector<std::string>{
                                                "  upgrade  zlib     1.3-1 -> 1.3.1-1",
                                                "  install  openssl  3.4-1",
                                                "  remove   tool     2-1",
                                            });
}

TEST_CASE("versions and sizes are shown for people", "[cli]") {
    CHECK(kpb::cli::version_text(0, "1.3", 2) == "1.3-2");
    CHECK(kpb::cli::version_text(1, "1.3", 2) == "1:1.3-2");
    CHECK(kpb::cli::size_text(512) == "512 B");
    CHECK(kpb::cli::size_text(1536) == "1.5 KiB");
    CHECK(kpb::cli::size_text(std::uint64_t{5} * 1024 * 1024) == "5.0 MiB");
}
