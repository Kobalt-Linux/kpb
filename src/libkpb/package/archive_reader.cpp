// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/archive_reader.hpp"

#include <string>
#include <utility>

#include <archive.h>
#include <archive_entry.h>
#include <sys/stat.h>

namespace kpb::package {

namespace {

/// libarchive's own buffer size when reading from a file.
constexpr std::size_t read_block_size = std::size_t{64} * 1024;

std::optional<std::string> optional_text(const char* text) {
    return text == nullptr ? std::nullopt : std::optional<std::string>(text);
}

ArchiveEntryKind kind_of(archive_entry* entry) noexcept {
    if (archive_entry_hardlink(entry) != nullptr) {
        return ArchiveEntryKind::Hardlink;
    }
    switch (archive_entry_filetype(entry)) {
    case AE_IFREG:
        return ArchiveEntryKind::RegularFile;
    case AE_IFDIR:
        return ArchiveEntryKind::Directory;
    case AE_IFLNK:
        return ArchiveEntryKind::Symlink;
    default:
        return ArchiveEntryKind::Other;
    }
}

/// ustar, pax interchange and pax restricted can all be read as pax (D83).
bool is_accepted_tar_variant(int format) noexcept {
    return format == ARCHIVE_FORMAT_TAR_USTAR || format == ARCHIVE_FORMAT_TAR_PAX_INTERCHANGE ||
           format == ARCHIVE_FORMAT_TAR_PAX_RESTRICTED;
}

} // namespace

void ArchiveReader::Closer::operator()(archive* handle) const noexcept {
    archive_read_free(handle);
}

ArchiveReader::ArchiveReader(std::filesystem::path file,
                             std::unique_ptr<archive, Closer> handle) noexcept
    : file_(std::move(file)), handle_(std::move(handle)) {}

core::Expected<ArchiveReader> ArchiveReader::open(const std::filesystem::path& file) {
    std::unique_ptr<archive, Closer> handle(archive_read_new());
    if (!handle) {
        return std::unexpected(
            core::Error(core::ErrorCode::PackageArchiveFailed, {file.string(), {}}));
    }
    // Only what a package may use is enabled: any other compression or archive
    // format fails to open, and no other decompressor runs on untrusted input.
    archive_read_support_filter_zstd(handle.get());
    archive_read_support_format_tar(handle.get());

    ArchiveReader reader(file, std::move(handle));
    if (archive_read_open_filename(reader.handle_.get(), file.c_str(), read_block_size) !=
        ARCHIVE_OK) {
        return std::unexpected(reader.archive_error());
    }
    return reader;
}

core::Expected<std::optional<ArchiveEntryHeader>> ArchiveReader::next_header() {
    archive_entry* entry = nullptr;
    const int result = archive_read_next_header(handle_.get(), &entry);
    if (result == ARCHIVE_EOF) {
        return std::nullopt;
    }
    if (result != ARCHIVE_OK) {
        return std::unexpected(archive_error());
    }
    if (auto container = check_container(); !container) {
        return std::unexpected(container.error());
    }

    const char* path = archive_entry_pathname(entry);
    return ArchiveEntryHeader{
        .path = path == nullptr ? std::string{} : std::string(path),
        .kind = kind_of(entry),
        .permissions = static_cast<std::uint32_t>(archive_entry_perm(entry)) & 07777U,
        .owner_name = optional_text(archive_entry_uname(entry)),
        .group_name = optional_text(archive_entry_gname(entry)),
        .size = static_cast<std::uint64_t>(archive_entry_size(entry)),
        .symlink_target = optional_text(archive_entry_symlink(entry)),
    };
}

core::Expected<std::size_t> ArchiveReader::read_data(std::span<std::uint8_t> buffer) {
    const la_ssize_t result = archive_read_data(handle_.get(), buffer.data(), buffer.size());
    if (result < 0) {
        return std::unexpected(archive_error());
    }
    return static_cast<std::size_t>(result);
}

core::Expected<void> ArchiveReader::check_container() const {
    // Filter 0 is the one closest to the data handed out: zstd, then nothing else.
    const bool is_zstd = archive_filter_count(handle_.get()) == 2 &&
                         archive_filter_code(handle_.get(), 0) == ARCHIVE_FILTER_ZSTD;
    if (!is_zstd) {
        return std::unexpected(
            core::Error(core::ErrorCode::PackageInvalidContainer, {file_.string(), "compression"}));
    }
    if (!is_accepted_tar_variant(archive_format(handle_.get()))) {
        return std::unexpected(
            core::Error(core::ErrorCode::PackageInvalidContainer, {file_.string(), "format"}));
    }
    return {};
}

core::Error ArchiveReader::archive_error() const {
    const char* message = archive_error_string(handle_.get());
    return core::Error(core::ErrorCode::PackageArchiveFailed,
                       {file_.string(), message == nullptr ? std::string{} : message});
}

} // namespace kpb::package
