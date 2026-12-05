// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/source_archive.hpp"

#include <memory>

#include <archive.h>
#include <archive_entry.h>

namespace kpb::build {

namespace {

constexpr std::size_t read_block_size = 65536;

constexpr int extract_flags = ARCHIVE_EXTRACT_TIME | ARCHIVE_EXTRACT_PERM |
                              ARCHIVE_EXTRACT_SECURE_SYMLINKS | ARCHIVE_EXTRACT_SECURE_NODOTDOT;

struct ReaderCloser {
    void operator()(archive* handle) const noexcept { archive_read_free(handle); }
};

struct WriterCloser {
    void operator()(archive* handle) const noexcept { archive_write_free(handle); }
};

using Reader = std::unique_ptr<archive, ReaderCloser>;
using Writer = std::unique_ptr<archive, WriterCloser>;

std::unexpected<core::Error> failed(const std::string& name, std::string reason) {
    return std::unexpected(
        core::Error(core::ErrorCode::SourceExtractionFailed, {name, std::move(reason)}));
}

std::unexpected<core::Error> failed(const std::string& name, archive* handle) {
    const char* message = archive_error_string(handle);
    return failed(name, message != nullptr ? message : std::string{});
}

/// Relative and without "..": a path that stays inside the destination.
bool stays_inside(std::string_view path) noexcept {
    if (path.empty() || path.starts_with('/')) {
        return false;
    }
    while (!path.empty()) {
        const auto slash = path.find('/');
        if (path.substr(0, slash) == "..") {
            return false;
        }
        if (slash == std::string_view::npos) {
            break;
        }
        path.remove_prefix(slash + 1);
    }
    return true;
}

/// Moves the entry, and the source of a hardlink, under `destination`.
core::Expected<void> relocate(archive_entry* entry, const std::filesystem::path& destination,
                              const std::string& name) {
    const char* path = archive_entry_pathname(entry);
    if (path == nullptr || !stays_inside(path)) {
        return failed(name, path != nullptr ? path : std::string{});
    }
    archive_entry_set_pathname(entry, (destination / path).c_str());

    const char* hardlink = archive_entry_hardlink(entry);
    if (hardlink != nullptr) {
        if (!stays_inside(hardlink)) {
            return failed(name, hardlink);
        }
        archive_entry_set_hardlink(entry, (destination / hardlink).c_str());
    }
    return {};
}

core::Expected<void> copy_data(archive* reader, archive* writer, const std::string& name) {
    while (true) {
        const void* block = nullptr;
        std::size_t size = 0;
        la_int64_t offset = 0;
        const int result = archive_read_data_block(reader, &block, &size, &offset);
        if (result == ARCHIVE_EOF) {
            return {};
        }
        if (result != ARCHIVE_OK) {
            return failed(name, reader);
        }
        if (archive_write_data_block(writer, block, size, offset) != ARCHIVE_OK) {
            return failed(name, writer);
        }
    }
}

core::Expected<void> extract_entries(archive* reader, archive* writer,
                                     const std::filesystem::path& destination,
                                     const std::string& name) {
    while (true) {
        archive_entry* entry = nullptr;
        const int result = archive_read_next_header(reader, &entry);
        if (result == ARCHIVE_EOF) {
            return {};
        }
        if (result != ARCHIVE_OK) {
            return failed(name, reader);
        }
        auto extracted = relocate(entry, destination, name).and_then([&] -> core::Expected<void> {
            if (archive_write_header(writer, entry) != ARCHIVE_OK) {
                return failed(name, writer);
            }
            return copy_data(reader, writer, name);
        });
        if (!extracted) {
            return extracted;
        }
        if (archive_write_finish_entry(writer) != ARCHIVE_OK) {
            return failed(name, writer);
        }
    }
}

} // namespace

bool is_extractable_archive(std::string_view name) noexcept {
    constexpr std::string_view tar_infix = ".tar.";
    const auto tar = name.rfind(tar_infix);
    if (tar != std::string_view::npos && tar + tar_infix.size() < name.size()) {
        return true;
    }
    return name.ends_with(".tgz") || name.ends_with(".zip");
}

core::Expected<void> extract_archive(const fetch::FetchedSource& source,
                                     const std::filesystem::path& destination) {
    const std::string& name = source.name;
    const Reader reader(archive_read_new());
    const Writer writer(archive_write_disk_new());
    if (!reader || !writer) {
        return failed(name, std::string{});
    }
    archive_read_support_filter_all(reader.get());
    archive_read_support_format_tar(reader.get());
    archive_read_support_format_zip(reader.get());
    archive_write_disk_set_options(writer.get(), extract_flags);

    if (archive_read_open_filename(reader.get(), source.file.c_str(), read_block_size) !=
        ARCHIVE_OK) {
        return failed(name, reader.get());
    }
    auto extracted = extract_entries(reader.get(), writer.get(), destination, name);
    if (extracted && archive_write_close(writer.get()) != ARCHIVE_OK) {
        return failed(name, writer.get());
    }
    return extracted;
}

} // namespace kpb::build
