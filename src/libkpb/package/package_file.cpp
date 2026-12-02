// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_file.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

#include "crypto/sha256_hasher.hpp"
#include "package/manifest_parser.hpp"
#include "package/package_info_parser.hpp"

namespace kpb::package {

namespace {

constexpr std::string_view info_entry_name = ".KPKGINFO";
constexpr std::string_view manifest_entry_name = ".FILES";
constexpr std::string_view install_entry_name = ".INSTALL";

// Largest metadata entries accepted, read whole into memory (D85).
constexpr std::uint64_t mebibyte = std::uint64_t{1024} * 1024;
constexpr std::uint64_t max_info_size = 1 * mebibyte;
constexpr std::uint64_t max_install_size = 1 * mebibyte;
constexpr std::uint64_t max_manifest_size = 64 * mebibyte;

constexpr std::size_t copy_buffer_size = std::size_t{64} * 1024;

std::unexpected<core::Error> mismatch(std::string_view path, std::string_view field) {
    return std::unexpected(core::Error(core::ErrorCode::PackageManifestMismatch,
                                       {std::string(path), std::string(field)}));
}

std::unexpected<core::Error> error_for_path(core::ErrorCode code, std::string_view path) {
    return std::unexpected(core::Error(code, {std::string(path)}));
}

/// Reads a whole metadata entry, which must be a regular file within `limit`.
core::Expected<std::string> read_metadata_entry(ArchiveReader& reader,
                                                const ArchiveEntryHeader& header,
                                                std::string_view name, std::uint64_t limit) {
    if (header.kind != ArchiveEntryKind::RegularFile) {
        return error_for_path(core::ErrorCode::PackageMissingMetadata, name);
    }
    if (header.size > limit) {
        return error_for_path(core::ErrorCode::PackageMetadataTooLarge, name);
    }

    std::string contents(static_cast<std::size_t>(header.size), '\0');
    std::size_t filled = 0;
    while (filled < contents.size()) {
        auto* destination = reinterpret_cast<std::uint8_t*>(contents.data()) + filled;
        const auto read = reader.read_data({destination, contents.size() - filled});
        if (!read) {
            return std::unexpected(read.error());
        }
        if (*read == 0) {
            break;
        }
        filled += *read;
    }
    if (filled != contents.size()) {
        return error_for_path(core::ErrorCode::PackageMissingMetadata, name);
    }
    return contents;
}

/// The next header, which must exist and carry the given metadata name.
core::Expected<ArchiveEntryHeader> expect_metadata_header(ArchiveReader& reader,
                                                          std::string_view name) {
    auto header = reader.next_header();
    if (!header) {
        return std::unexpected(header.error());
    }
    if (!*header || (*header)->path != name) {
        return error_for_path(core::ErrorCode::PackageMissingMetadata, name);
    }
    return std::move(**header);
}

/// The path to compare with .FILES: a directory may carry one trailing '/' (D84).
std::string_view comparable_path(const ArchiveEntryHeader& header) noexcept {
    std::string_view path = header.path;
    if (header.kind == ArchiveEntryKind::Directory && path.ends_with('/')) {
        path.remove_suffix(1);
    }
    return path;
}

bool kind_matches(ArchiveEntryKind kind, EntryType type) noexcept {
    switch (type) {
    case EntryType::File:
        return kind == ArchiveEntryKind::RegularFile;
    case EntryType::Directory:
        return kind == ArchiveEntryKind::Directory;
    case EntryType::Symlink:
        return kind == ArchiveEntryKind::Symlink;
    }
    return false;
}

/// Checks a tar header against the .FILES entry at the same position (D52).
core::Expected<void> check_header(const ArchiveEntryHeader& header, const ManifestEntry& expected) {
    if (header.kind == ArchiveEntryKind::Hardlink || header.kind == ArchiveEntryKind::Other) {
        return error_for_path(core::ErrorCode::PackageForbiddenEntry, header.path);
    }
    if (comparable_path(header) != expected.path) {
        return mismatch(header.path, "path");
    }
    if (!kind_matches(header.kind, expected.type)) {
        return mismatch(expected.path, "type");
    }
    if (header.permissions != expected.mode) {
        return mismatch(expected.path, "mode");
    }
    if (header.owner_name != expected.owner) {
        return mismatch(expected.path, "owner");
    }
    if (header.group_name != expected.group) {
        return mismatch(expected.path, "group");
    }
    if (expected.type == EntryType::File && header.size != expected.size) {
        return mismatch(expected.path, "size");
    }
    if (expected.type == EntryType::Symlink && header.symlink_target != expected.link_target) {
        return mismatch(expected.path, "target");
    }
    return {};
}

} // namespace

PackageFile::PackageFile(ArchiveReader reader, PackageInfo info,
                         std::vector<ManifestEntry> manifest,
                         std::optional<std::string> install_script,
                         std::optional<ArchiveEntryHeader> first_payload_header) noexcept
    : reader_(std::move(reader)), info_(std::move(info)), manifest_(std::move(manifest)),
      install_script_(std::move(install_script)), pending_header_(std::move(first_payload_header)) {
}

core::Expected<PackageFile> PackageFile::open(const std::filesystem::path& file) {
    auto reader = ArchiveReader::open(file);
    if (!reader) {
        return std::unexpected(reader.error());
    }

    const auto info_header = expect_metadata_header(*reader, info_entry_name);
    if (!info_header) {
        return std::unexpected(info_header.error());
    }
    const auto info_text =
        read_metadata_entry(*reader, *info_header, info_entry_name, max_info_size);
    if (!info_text) {
        return std::unexpected(info_text.error());
    }
    auto info = parse_package_info(*info_text);
    if (!info) {
        return std::unexpected(info.error());
    }

    const auto manifest_header = expect_metadata_header(*reader, manifest_entry_name);
    if (!manifest_header) {
        return std::unexpected(manifest_header.error());
    }
    const auto manifest_text =
        read_metadata_entry(*reader, *manifest_header, manifest_entry_name, max_manifest_size);
    if (!manifest_text) {
        return std::unexpected(manifest_text.error());
    }
    auto manifest = parse_manifest(*manifest_text);
    if (!manifest) {
        return std::unexpected(manifest.error());
    }

    // .INSTALL is optional: if the third entry is something else, it is the
    // first payload entry and is kept for read_payload().
    auto third_header = reader->next_header();
    if (!third_header) {
        return std::unexpected(third_header.error());
    }
    std::optional<std::string> install_script;
    if (*third_header && (*third_header)->path == install_entry_name) {
        auto script =
            read_metadata_entry(*reader, **third_header, install_entry_name, max_install_size);
        if (!script) {
            return std::unexpected(script.error());
        }
        install_script = std::move(*script);
        third_header = reader->next_header();
        if (!third_header) {
            return std::unexpected(third_header.error());
        }
    }

    return PackageFile(std::move(*reader), std::move(*info), std::move(*manifest),
                       std::move(install_script), std::move(*third_header));
}

const PackageInfo& PackageFile::info() const noexcept {
    return info_;
}

const std::vector<ManifestEntry>& PackageFile::manifest() const noexcept {
    return manifest_;
}

const std::optional<std::string>& PackageFile::install_script() const noexcept {
    return install_script_;
}

core::Expected<void> PackageFile::read_payload(PayloadSink& sink) {
    if (payload_consumed_) {
        return std::unexpected(core::Error(core::ErrorCode::PackagePayloadConsumed));
    }
    payload_consumed_ = true;

    std::size_t position = 0;
    std::optional<ArchiveEntryHeader> header = std::move(pending_header_);
    while (header) {
        if (position >= manifest_.size()) {
            return error_for_path(core::ErrorCode::PackageUnlistedEntry, header->path);
        }
        if (auto read = read_payload_entry(*header, manifest_[position], sink); !read) {
            return read;
        }
        ++position;

        auto next = reader_.next_header();
        if (!next) {
            return std::unexpected(next.error());
        }
        header = std::move(*next);
    }

    if (position < manifest_.size()) {
        return error_for_path(core::ErrorCode::PackageMissingEntry, manifest_[position].path);
    }
    return {};
}

core::Expected<void> PackageFile::read_payload_entry(const ArchiveEntryHeader& header,
                                                     const ManifestEntry& expected,
                                                     PayloadSink& sink) {
    if (auto checked = check_header(header, expected); !checked) {
        return checked;
    }
    switch (expected.type) {
    case EntryType::Directory:
        return sink.add_directory(expected);
    case EntryType::Symlink:
        return sink.add_symlink(expected);
    case EntryType::File:
        return stream_file(expected, sink);
    }
    return {};
}

core::Expected<void> PackageFile::stream_file(const ManifestEntry& expected, PayloadSink& sink) {
    auto hasher = crypto::Sha256Hasher::create();
    if (!hasher) {
        return std::unexpected(hasher.error());
    }
    if (auto begun = sink.begin_file(expected); !begun) {
        return begun;
    }

    std::array<std::uint8_t, copy_buffer_size> buffer{};
    std::uint64_t total = 0;
    while (true) {
        const auto read = reader_.read_data(buffer);
        if (!read) {
            return std::unexpected(read.error());
        }
        if (*read == 0) {
            break;
        }
        const std::span<const std::uint8_t> chunk(buffer.data(), *read);
        total += *read;
        if (auto hashed = hasher->update(chunk); !hashed) {
            return hashed;
        }
        if (auto written = sink.write_file_data(chunk); !written) {
            return written;
        }
    }

    if (total != expected.size) {
        return mismatch(expected.path, "size");
    }
    const auto digest = hasher->finish();
    if (!digest) {
        return std::unexpected(digest.error());
    }
    if (*digest != expected.sha256) {
        return error_for_path(core::ErrorCode::PackageHashMismatch, expected.path);
    }
    return sink.end_file(expected);
}

} // namespace kpb::package
