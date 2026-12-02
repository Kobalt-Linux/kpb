// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/archive_writer.hpp"

#include <string>
#include <utility>

#include <archive.h>
#include <archive_entry.h>
#include <sys/types.h>

#include "package/capability_xattr.hpp"

namespace kpb::package {

namespace {

struct EntryFreer {
    void operator()(archive_entry* entry) const noexcept { archive_entry_free(entry); }
};

unsigned int file_type_of(EntryType type) noexcept {
    switch (type) {
    case EntryType::File:
        return AE_IFREG;
    case EntryType::Directory:
        return AE_IFDIR;
    case EntryType::Symlink:
        return AE_IFLNK;
    }
    return AE_IFREG;
}

} // namespace

void ArchiveWriter::Freer::operator()(archive* handle) const noexcept {
    archive_write_free(handle);
}

ArchiveWriter::ArchiveWriter(std::filesystem::path file,
                             std::unique_ptr<archive, Freer> handle) noexcept
    : file_(std::move(file)), handle_(std::move(handle)) {}

core::Expected<ArchiveWriter> ArchiveWriter::create(const std::filesystem::path& file,
                                                    int compression_level) {
    std::unique_ptr<archive, Freer> handle(archive_write_new());
    if (!handle) {
        return std::unexpected(
            core::Error(core::ErrorCode::PackageWriteFailed, {file.string(), {}}));
    }
    ArchiveWriter writer(file, std::move(handle));
    archive* raw = writer.handle_.get();

    // threads=0 lets zstd use every available core.
    const std::string options =
        "zstd:compression-level=" + std::to_string(compression_level) + ",zstd:threads=0";
    if (archive_write_add_filter_zstd(raw) != ARCHIVE_OK ||
        archive_write_set_format_pax_restricted(raw) != ARCHIVE_OK ||
        archive_write_set_options(raw, options.c_str()) != ARCHIVE_OK ||
        archive_write_open_filename(raw, file.c_str()) != ARCHIVE_OK) {
        return std::unexpected(writer.archive_error());
    }
    return writer;
}

core::Expected<void> ArchiveWriter::add_entry(const ArchiveEntryToWrite& entry) {
    const std::unique_ptr<archive_entry, EntryFreer> header(archive_entry_new());
    archive_entry_set_pathname(header.get(), entry.path.c_str());
    archive_entry_set_filetype(header.get(), file_type_of(entry.type));
    archive_entry_set_perm(header.get(), static_cast<mode_t>(entry.mode));
    archive_entry_set_uname(header.get(), entry.owner.c_str());
    archive_entry_set_gname(header.get(), entry.group.c_str());
    archive_entry_set_uid(header.get(), 0);
    archive_entry_set_gid(header.get(), 0);
    archive_entry_set_mtime(header.get(), entry.mtime, 0);
    archive_entry_set_size(header.get(), static_cast<la_int64_t>(entry.size));
    if (entry.symlink_target) {
        archive_entry_set_symlink(header.get(), entry.symlink_target->c_str());
    }
    if (entry.capability_xattr) {
        const std::string name(capability_xattr_name);
        archive_entry_xattr_add_entry(header.get(), name.c_str(), entry.capability_xattr->data(),
                                      entry.capability_xattr->size());
    }

    if (archive_write_header(handle_.get(), header.get()) != ARCHIVE_OK) {
        return std::unexpected(archive_error());
    }
    return {};
}

core::Expected<void> ArchiveWriter::write_data(std::span<const std::uint8_t> data) {
    const la_ssize_t written = archive_write_data(handle_.get(), data.data(), data.size());
    if (written < 0 || static_cast<std::size_t>(written) != data.size()) {
        return std::unexpected(archive_error());
    }
    return {};
}

core::Expected<void> ArchiveWriter::close() {
    if (archive_write_close(handle_.get()) != ARCHIVE_OK) {
        return std::unexpected(archive_error());
    }
    return {};
}

core::Error ArchiveWriter::archive_error() const {
    const char* message = archive_error_string(handle_.get());
    return core::Error(core::ErrorCode::PackageWriteFailed,
                       {file_.string(), message == nullptr ? std::string{} : message});
}

} // namespace kpb::package
