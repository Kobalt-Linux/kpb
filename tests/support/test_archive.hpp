// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace kpb::tests {

/// One entry to write into a test archive, valid or deliberately broken.
struct TestEntry {
    enum class Kind : std::uint8_t { File, Directory, Symlink, Hardlink, Fifo };

    std::string path;
    Kind kind;
    std::uint32_t mode;
    std::string owner;
    std::string group;
    std::string content;             ///< Files only.
    std::string link_target;         ///< Symlink target, or hardlink source.
    std::optional<std::string> caps; ///< Files only, in the manifest; cap_from_text(3) notation.
};

TestEntry file_entry(std::string path, std::string content, std::uint32_t mode = 0644);
TestEntry directory_entry(std::string path, std::uint32_t mode = 0755);
TestEntry symlink_entry(std::string path, std::string target);

enum class TestCompression : std::uint8_t { Zstd, Gzip };
enum class TestTarFormat : std::uint8_t { PaxRestricted, Gnu };

/// Writes the entries, in order, into a tar archive.
void write_test_archive(const std::filesystem::path& file, std::span<const TestEntry> entries,
                        TestCompression compression = TestCompression::Zstd,
                        TestTarFormat format = TestTarFormat::PaxRestricted);

/// The .FILES text that matches these payload entries, hashes included.
[[nodiscard]] std::string manifest_for(std::span<const TestEntry> payload);

/// A valid .KPKGINFO for a package called `name`.
[[nodiscard]] std::string package_info_for(const std::string& name);

/// A complete valid package: metadata first, then `payload` with a matching .FILES.
[[nodiscard]] std::vector<TestEntry> valid_package_entries(std::span<const TestEntry> payload);

/// The mtime stored for `path` in an archive, if the entry exists.
[[nodiscard]] std::optional<std::int64_t> archive_mtime_of(const std::filesystem::path& file,
                                                           const std::string& path);

/// The value of extended attribute `name` stored for `path`, if any.
[[nodiscard]] std::optional<std::vector<std::uint8_t>>
archive_xattr_of(const std::filesystem::path& file, const std::string& path,
                 const std::string& name);

} // namespace kpb::tests
