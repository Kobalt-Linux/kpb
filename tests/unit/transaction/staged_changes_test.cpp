// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/staged_changes.hpp"

#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>

#include "temporary_directory.hpp"

using kpb::transaction::StagedChanges;

namespace {

void write(const std::filesystem::path& file, const std::string& text) {
    std::ofstream(file) << text;
}

} // namespace

TEST_CASE("commit renames the staged files to their final paths (D111)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    const auto final_path = root.path() / "file";
    const auto temporary = root.path() / "file.kpb-tmp";
    write(final_path, "old");
    write(temporary, "new");

    StagedChanges changes;
    changes.add_staged_file(temporary, final_path);
    REQUIRE(changes.commit());
    CHECK_FALSE(std::filesystem::exists(temporary));
    CHECK(std::filesystem::file_size(final_path) == 3);
}

TEST_CASE("discarding removes staged files and created directories (D111)", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    const auto directory = root.path() / "usr";
    const auto nested = directory / "bin";
    std::filesystem::create_directories(nested);
    write(nested / "tool.kpb-tmp", "partial");
    write(root.path() / "kept", "untouched");

    {
        StagedChanges changes;
        changes.add_created_directory(directory);
        changes.add_created_directory(nested);
        changes.add_staged_file(nested / "tool.kpb-tmp", nested / "tool");
        // Destroyed without commit(): discarded.
    }
    CHECK_FALSE(std::filesystem::exists(directory));
    CHECK(std::filesystem::exists(root.path() / "kept"));
}

TEST_CASE("a failed rename deletes the rest of the staged files", "[transaction]") {
    const kpb::tests::TemporaryDirectory root;
    write(root.path() / "b.kpb-tmp", "b");

    StagedChanges changes;
    changes.add_staged_file(root.path() / "a.kpb-tmp", root.path() / "a"); // never written
    changes.add_staged_file(root.path() / "b.kpb-tmp", root.path() / "b");
    const auto committed = changes.commit();
    REQUIRE_FALSE(committed);
    CHECK(committed.error().code() == kpb::core::ErrorCode::FileRenameFailed);
    CHECK_FALSE(std::filesystem::exists(root.path() / "b.kpb-tmp"));
}
