// SPDX-License-Identifier: GPL-3.0-or-later
#include "test_archive.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

#include <archive.h>
#include <archive_entry.h>

#include "crypto/sha256_hasher.hpp"
#include "package/manifest_writer.hpp"

namespace kpb::tests {

namespace {

struct ArchiveFreer {
    void operator()(archive* handle) const noexcept { archive_write_free(handle); }
};

struct EntryFreer {
    void operator()(archive_entry* entry) const noexcept { archive_entry_free(entry); }
};

void check(int result, archive* handle) {
    if (result != ARCHIVE_OK) {
        throw std::runtime_error(archive_error_string(handle));
    }
}

unsigned int file_type_of(TestEntry::Kind kind) {
    switch (kind) {
    case TestEntry::Kind::File:
    case TestEntry::Kind::Hardlink:
        return AE_IFREG;
    case TestEntry::Kind::Directory:
        return AE_IFDIR;
    case TestEntry::Kind::Symlink:
        return AE_IFLNK;
    case TestEntry::Kind::Fifo:
        return AE_IFIFO;
    }
    return AE_IFREG;
}

std::span<const std::uint8_t> bytes_of(const std::string& text) {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

TestEntry base_entry(std::string path, TestEntry::Kind kind, std::uint32_t mode) {
    return TestEntry{.path = std::move(path),
                     .kind = kind,
                     .mode = mode,
                     .owner = "root",
                     .group = "root",
                     .content = {},
                     .link_target = {},
                     .caps = std::nullopt};
}

} // namespace

TestEntry file_entry(std::string path, std::string content, std::uint32_t mode) {
    TestEntry entry = base_entry(std::move(path), TestEntry::Kind::File, mode);
    entry.content = std::move(content);
    return entry;
}

TestEntry directory_entry(std::string path, std::uint32_t mode) {
    return base_entry(std::move(path), TestEntry::Kind::Directory, mode);
}

TestEntry symlink_entry(std::string path, std::string target) {
    TestEntry entry = base_entry(std::move(path), TestEntry::Kind::Symlink, 0777);
    entry.link_target = std::move(target);
    return entry;
}

void write_test_archive(const std::filesystem::path& file, std::span<const TestEntry> entries,
                        TestCompression compression, TestTarFormat format) {
    const std::unique_ptr<archive, ArchiveFreer> handle(archive_write_new());
    archive* writer = handle.get();
    check(compression == TestCompression::Zstd ? archive_write_add_filter_zstd(writer)
                                               : archive_write_add_filter_gzip(writer),
          writer);
    check(format == TestTarFormat::PaxRestricted ? archive_write_set_format_pax_restricted(writer)
                                                 : archive_write_set_format_gnutar(writer),
          writer);
    check(archive_write_open_filename(writer, file.c_str()), writer);

    for (const TestEntry& test_entry : entries) {
        const std::unique_ptr<archive_entry, EntryFreer> entry(archive_entry_new());
        archive_entry_set_pathname(entry.get(), test_entry.path.c_str());
        archive_entry_set_filetype(entry.get(), file_type_of(test_entry.kind));
        archive_entry_set_perm(entry.get(), test_entry.mode);
        archive_entry_set_uname(entry.get(), test_entry.owner.c_str());
        archive_entry_set_gname(entry.get(), test_entry.group.c_str());
        archive_entry_set_uid(entry.get(), 0);
        archive_entry_set_gid(entry.get(), 0);
        if (test_entry.kind == TestEntry::Kind::Symlink) {
            archive_entry_set_symlink(entry.get(), test_entry.link_target.c_str());
        }
        if (test_entry.kind == TestEntry::Kind::Hardlink) {
            archive_entry_set_hardlink(entry.get(), test_entry.link_target.c_str());
        }
        const bool has_data = test_entry.kind == TestEntry::Kind::File;
        archive_entry_set_size(entry.get(),
                               has_data ? static_cast<la_int64_t>(test_entry.content.size()) : 0);
        check(archive_write_header(writer, entry.get()), writer);
        if (has_data && !test_entry.content.empty()) {
            archive_write_data(writer, test_entry.content.data(), test_entry.content.size());
        }
    }
    check(archive_write_close(writer), writer);
}

std::string manifest_for(std::span<const TestEntry> payload) {
    std::vector<package::ManifestEntry> manifest;
    for (const TestEntry& test_entry : payload) {
        package::ManifestEntry entry;
        entry.mode = test_entry.mode;
        entry.owner = test_entry.owner;
        entry.group = test_entry.group;
        entry.path = test_entry.path;
        switch (test_entry.kind) {
        case TestEntry::Kind::Directory:
            entry.type = package::EntryType::Directory;
            break;
        case TestEntry::Kind::Symlink:
            entry.type = package::EntryType::Symlink;
            entry.link_target = test_entry.link_target;
            break;
        default:
            entry.type = package::EntryType::File;
            entry.size = test_entry.content.size();
            entry.sha256 = crypto::sha256_of(bytes_of(test_entry.content)).value();
            entry.caps = test_entry.caps;
            break;
        }
        manifest.push_back(std::move(entry));
    }
    return package::to_manifest_text(manifest);
}

std::string package_info_for(const std::string& name) {
    return "format = 1\npkgname = " + name +
           "\npkgver = 1.0-1\npkgdesc = Test package\narch = x86_64\n"
           "license = MIT\nbuilddate = 1764280800\nsize = 0\n";
}

std::vector<TestEntry> valid_package_entries(std::span<const TestEntry> payload) {
    std::vector<TestEntry> entries = {
        file_entry(".KPKGINFO", package_info_for("sample")),
        file_entry(".FILES", manifest_for(payload)),
    };
    entries.insert(entries.end(), payload.begin(), payload.end());
    return entries;
}

} // namespace kpb::tests

namespace kpb::tests {

namespace {

struct ReadArchiveFreer {
    void operator()(archive* handle) const noexcept { archive_read_free(handle); }
};

/// Calls `visit` with the entry named `path` and returns what it returns.
template <typename Result, typename Visitor>
std::optional<Result> visit_entry(const std::filesystem::path& file, const std::string& path,
                                  Visitor visit) {
    const std::unique_ptr<archive, ReadArchiveFreer> handle(archive_read_new());
    archive_read_support_filter_all(handle.get());
    archive_read_support_format_all(handle.get());
    if (archive_read_open_filename(handle.get(), file.c_str(), 10240) != ARCHIVE_OK) {
        throw std::runtime_error(archive_error_string(handle.get()));
    }
    archive_entry* entry = nullptr;
    while (archive_read_next_header(handle.get(), &entry) == ARCHIVE_OK) {
        if (path == archive_entry_pathname(entry)) {
            return visit(entry);
        }
    }
    return std::nullopt;
}

} // namespace

std::optional<std::int64_t> archive_mtime_of(const std::filesystem::path& file,
                                             const std::string& path) {
    return visit_entry<std::int64_t>(file, path, [](archive_entry* entry) {
        return static_cast<std::int64_t>(archive_entry_mtime(entry));
    });
}

std::optional<std::vector<std::uint8_t>> archive_xattr_of(const std::filesystem::path& file,
                                                          const std::string& path,
                                                          const std::string& name) {
    const auto found = visit_entry<std::optional<std::vector<std::uint8_t>>>(
        file, path, [&name](archive_entry* entry) -> std::optional<std::vector<std::uint8_t>> {
            archive_entry_xattr_reset(entry);
            const char* xattr_name = nullptr;
            const void* value = nullptr;
            std::size_t size = 0;
            while (archive_entry_xattr_next(entry, &xattr_name, &value, &size) == ARCHIVE_OK) {
                if (name == xattr_name) {
                    const auto* bytes = static_cast<const std::uint8_t*>(value);
                    return std::vector<std::uint8_t>(bytes, bytes + size);
                }
            }
            return std::nullopt;
        });
    return found ? *found : std::nullopt;
}

} // namespace kpb::tests
