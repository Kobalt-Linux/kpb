// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "package/archive_entry_header.hpp"
#include "package/archive_reader.hpp"
#include "package/manifest_entry.hpp"
#include "package/package_info.hpp"
#include "package/payload_sink.hpp"

namespace kpb::package {

/// A .kpkg.tar.zst opened for installation (docs/spec/pacote.md).
///
/// The archive is read in a single pass: open() reads and checks the metadata
/// entries, which come first (.KPKGINFO, .FILES and an optional .INSTALL), and
/// read_payload() then streams the rest. Reading the file once means the payload
/// cannot change between the checks and the extraction.
class PackageFile {
public:
    [[nodiscard]] static core::Expected<PackageFile> open(const std::filesystem::path& file);

    [[nodiscard]] const PackageInfo& info() const noexcept;
    [[nodiscard]] const std::vector<ManifestEntry>& manifest() const noexcept;
    [[nodiscard]] const std::optional<std::string>& install_script() const noexcept;

    /// Streams every payload entry to `sink`, checking each against .FILES: same
    /// position, path, type, mode, owner, group, size and target, plus the SHA-256
    /// of each file (D52). Can be called only once.
    [[nodiscard]] core::Expected<void> read_payload(PayloadSink& sink);

private:
    PackageFile(ArchiveReader reader, PackageInfo info, std::vector<ManifestEntry> manifest,
                std::optional<std::string> install_script,
                std::optional<ArchiveEntryHeader> first_payload_header) noexcept;

    [[nodiscard]] core::Expected<void> read_payload_entry(const ArchiveEntryHeader& header,
                                                          const ManifestEntry& expected,
                                                          PayloadSink& sink);
    [[nodiscard]] core::Expected<void> stream_file(const ManifestEntry& expected,
                                                   PayloadSink& sink);

    ArchiveReader reader_;
    PackageInfo info_;
    std::vector<ManifestEntry> manifest_;
    std::optional<std::string> install_script_;
    std::optional<ArchiveEntryHeader> pending_header_;
    bool payload_consumed_ = false;
};

} // namespace kpb::package
