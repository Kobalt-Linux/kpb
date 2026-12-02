// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_writer.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <string>
#include <system_error>

#include <sys/stat.h>

#include "crypto/sha256_hasher.hpp"
#include "fs/file_reader.hpp"
#include "package/archive_writer.hpp"
#include "package/capability_xattr.hpp"
#include "package/manifest_parser.hpp"
#include "package/manifest_writer.hpp"
#include "package/metadata_limits.hpp"
#include "package/package_info_parser.hpp"
#include "package/package_info_writer.hpp"

namespace kpb::package {

namespace {

constexpr std::uint32_t metadata_mode = 0644;
constexpr std::string_view root_owner = "root";
constexpr std::size_t copy_buffer_size = std::size_t{64} * 1024;

std::unexpected<core::Error> invalid_contents() {
    return std::unexpected(core::Error(core::ErrorCode::PackageInvalidContents));
}

std::unexpected<core::Error> source_changed(std::string_view path) {
    return std::unexpected(core::Error(core::ErrorCode::PackageSourceChanged, {std::string(path)}));
}

std::span<const std::uint8_t> bytes_of(std::string_view text) noexcept {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

/// The serialised metadata, checked so that the reader will accept it (D81, D82, D85).
struct MetadataTexts {
    std::string info;
    std::string manifest;
};

core::Expected<MetadataTexts> serialise_metadata(const PackageContents& contents) {
    MetadataTexts texts{.info = to_package_info_text(contents.info),
                        .manifest = to_manifest_text(contents.manifest)};
    const bool fits =
        texts.info.size() <= max_info_size && texts.manifest.size() <= max_manifest_size &&
        (!contents.install_script || contents.install_script->size() <= max_install_size);
    if (!fits || !parse_package_info(texts.info) || !parse_manifest(texts.manifest)) {
        return invalid_contents();
    }
    return texts;
}

core::Expected<void> write_metadata_entry(ArchiveWriter& writer, std::string_view name,
                                          std::string_view contents, std::int64_t mtime) {
    const ArchiveEntryToWrite entry{.path = std::string(name),
                                    .type = EntryType::File,
                                    .mode = metadata_mode,
                                    .owner = std::string(root_owner),
                                    .group = std::string(root_owner),
                                    .size = contents.size(),
                                    .mtime = mtime,
                                    .symlink_target = std::nullopt,
                                    .capability_xattr = std::nullopt};
    if (auto added = writer.add_entry(entry); !added) {
        return added;
    }
    return writer.write_data(bytes_of(contents));
}

/// Streams a file into the archive while hashing it, and checks it is still the
/// file the manifest describes.
core::Expected<void> copy_file(ArchiveWriter& writer, const std::filesystem::path& source,
                               const ManifestEntry& entry) {
    auto reader = fs::FileReader::open(source);
    if (!reader) {
        return std::unexpected(reader.error());
    }
    auto hasher = crypto::Sha256Hasher::create();
    if (!hasher) {
        return std::unexpected(hasher.error());
    }

    std::array<std::uint8_t, copy_buffer_size> buffer{};
    std::uint64_t total = 0;
    while (true) {
        const auto read = reader->read(buffer);
        if (!read) {
            return std::unexpected(read.error());
        }
        if (*read == 0) {
            break;
        }
        total += *read;
        // Never write more than the header announced.
        if (total > entry.size) {
            return source_changed(entry.path);
        }
        const std::span<const std::uint8_t> chunk(buffer.data(), *read);
        if (auto hashed = hasher->update(chunk); !hashed) {
            return hashed;
        }
        if (auto written = writer.write_data(chunk); !written) {
            return written;
        }
    }

    const auto digest = hasher->finish();
    if (!digest) {
        return std::unexpected(digest.error());
    }
    if (total != entry.size || *digest != entry.sha256) {
        return source_changed(entry.path);
    }
    return {};
}

/// The type the manifest expects, as found on disk without following links.
bool matches_type_on_disk(const struct stat& status, EntryType type) noexcept {
    switch (type) {
    case EntryType::File:
        return S_ISREG(status.st_mode);
    case EntryType::Directory:
        return S_ISDIR(status.st_mode);
    case EntryType::Symlink:
        return S_ISLNK(status.st_mode);
    }
    return false;
}

core::Expected<void> write_payload_entry(ArchiveWriter& writer, const std::filesystem::path& root,
                                         const ManifestEntry& entry, std::int64_t mtime_ceiling) {
    const std::filesystem::path source = root / entry.path;
    struct stat status{};
    if (::lstat(source.c_str(), &status) != 0 || !matches_type_on_disk(status, entry.type)) {
        return source_changed(entry.path);
    }

    ArchiveEntryToWrite header{.path = entry.path,
                               .type = entry.type,
                               .mode = entry.mode,
                               .owner = entry.owner,
                               .group = entry.group,
                               .size = entry.type == EntryType::File ? entry.size : 0,
                               .mtime = std::min<std::int64_t>(status.st_mtime, mtime_ceiling),
                               .symlink_target = entry.link_target,
                               .capability_xattr = std::nullopt};

    if (entry.type == EntryType::Symlink) {
        std::error_code error;
        if (std::filesystem::read_symlink(source, error).string() != entry.link_target || error) {
            return source_changed(entry.path);
        }
    }
    if (entry.caps) {
        auto xattr = capability_xattr_from_text(*entry.caps);
        if (!xattr) {
            return std::unexpected(xattr.error());
        }
        header.capability_xattr = std::move(*xattr);
    }

    if (auto added = writer.add_entry(header); !added) {
        return added;
    }
    if (entry.type == EntryType::File) {
        return copy_file(writer, source, entry);
    }
    return {};
}

core::Expected<void> write_archive(const std::filesystem::path& file,
                                   const PackageContents& contents, const MetadataTexts& metadata,
                                   int compression_level) {
    auto writer = ArchiveWriter::create(file, compression_level);
    if (!writer) {
        return std::unexpected(writer.error());
    }
    const std::int64_t build_date = contents.info.builddate;

    if (auto written = write_metadata_entry(*writer, info_entry_name, metadata.info, build_date);
        !written) {
        return written;
    }
    if (auto written =
            write_metadata_entry(*writer, manifest_entry_name, metadata.manifest, build_date);
        !written) {
        return written;
    }
    if (contents.install_script) {
        if (auto written = write_metadata_entry(*writer, install_entry_name,
                                                *contents.install_script, build_date);
            !written) {
            return written;
        }
    }

    for (const ManifestEntry& entry : contents.manifest) {
        if (auto written = write_payload_entry(*writer, contents.source_root, entry, build_date);
            !written) {
            return written;
        }
    }
    return writer->close();
}

} // namespace

core::Expected<void> write_package(const std::filesystem::path& output,
                                   const PackageContents& contents, int compression_level) {
    const auto metadata = serialise_metadata(contents);
    if (!metadata) {
        return std::unexpected(metadata.error());
    }

    std::filesystem::path partial = output;
    partial += ".part";

    auto written = write_archive(partial, contents, *metadata, compression_level);
    std::error_code error;
    if (written) {
        std::filesystem::rename(partial, output, error);
        if (!error) {
            return {};
        }
        written = std::unexpected(core::Error(core::ErrorCode::PackageWriteFailed,
                                              {output.string(), std::to_string(error.value())}));
    }
    std::filesystem::remove(partial, error);
    return written;
}

} // namespace kpb::package
