// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_root_scanner.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <string>
#include <system_error>

#include <sys/stat.h>

#include "crypto/sha256_hasher.hpp"
#include "fs/file_reader.hpp"
#include "package/field_rules.hpp"

namespace kpb::package {

namespace {

constexpr std::string_view root_owner = "root";
constexpr std::size_t hash_buffer_size = std::size_t{64} * 1024;

std::unexpected<core::Error> error_for_path(core::ErrorCode code, std::string_view path) {
    return std::unexpected(core::Error(code, {std::string(path)}));
}

/// Every path under `root`, relative to it, in byte order.
core::Expected<std::vector<std::string>> list_relative_paths(const std::filesystem::path& root) {
    std::error_code error;
    std::filesystem::recursive_directory_iterator iterator(root, error);
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::FileOpenFailed,
                                           {root.string(), std::to_string(error.value())}));
    }

    std::vector<std::string> paths;
    for (const auto end = std::filesystem::recursive_directory_iterator(); iterator != end;
         iterator.increment(error)) {
        if (error) {
            return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                               {root.string(), std::to_string(error.value())}));
        }
        // The iterator does not descend into symlinked directories by default.
        paths.push_back(iterator->path().lexically_relative(root).string());
    }
    std::ranges::sort(paths); // std::string compares bytes as unsigned: byte order
    return paths;
}

struct FileContent {
    std::uint64_t size = 0;
    core::Sha256Digest sha256{};
};

core::Expected<FileContent> hash_file(const std::filesystem::path& file) {
    auto reader = fs::FileReader::open(file);
    if (!reader) {
        return std::unexpected(reader.error());
    }
    auto hasher = crypto::Sha256Hasher::create();
    if (!hasher) {
        return std::unexpected(hasher.error());
    }

    std::array<std::uint8_t, hash_buffer_size> buffer{};
    FileContent content;
    while (true) {
        const auto read = reader->read(buffer);
        if (!read) {
            return std::unexpected(read.error());
        }
        if (*read == 0) {
            break;
        }
        content.size += *read;
        if (auto hashed = hasher->update({buffer.data(), *read}); !hashed) {
            return std::unexpected(hashed.error());
        }
    }

    const auto digest = hasher->finish();
    if (!digest) {
        return std::unexpected(digest.error());
    }
    content.sha256 = *digest;
    return content;
}

core::Expected<ManifestEntry> scan_entry(const std::filesystem::path& root,
                                         const std::string& relative_path) {
    if (!is_valid_package_path(relative_path)) {
        return error_for_path(core::ErrorCode::PackageInvalidSourcePath, relative_path);
    }
    const std::filesystem::path full_path = root / relative_path;

    struct stat status{};
    if (::lstat(full_path.c_str(), &status) != 0) {
        return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                           {full_path.string(), std::to_string(errno)}));
    }

    ManifestEntry entry;
    entry.path = relative_path;
    entry.mode = static_cast<std::uint32_t>(status.st_mode) & 07777U;
    entry.owner = root_owner;
    entry.group = root_owner;

    if (S_ISDIR(status.st_mode)) {
        entry.type = EntryType::Directory;
    } else if (S_ISLNK(status.st_mode)) {
        std::error_code error;
        const auto target = std::filesystem::read_symlink(full_path, error);
        if (error || !is_valid_single_line_text(target.string())) {
            return error_for_path(core::ErrorCode::PackageInvalidSourcePath, relative_path);
        }
        entry.type = EntryType::Symlink;
        entry.mode = 0777;
        entry.link_target = target.string();
    } else if (S_ISREG(status.st_mode)) {
        const auto content = hash_file(full_path);
        if (!content) {
            return std::unexpected(content.error());
        }
        entry.type = EntryType::File;
        entry.size = content->size;
        entry.sha256 = content->sha256;
    } else {
        return error_for_path(core::ErrorCode::PackageForbiddenEntry, relative_path);
    }
    return entry;
}

} // namespace

core::Expected<std::vector<ManifestEntry>> scan_package_root(const std::filesystem::path& root) {
    const auto paths = list_relative_paths(root);
    if (!paths) {
        return std::unexpected(paths.error());
    }

    std::vector<ManifestEntry> manifest;
    manifest.reserve(paths->size());
    for (const std::string& path : *paths) {
        auto entry = scan_entry(root, path);
        if (!entry) {
            return std::unexpected(entry.error());
        }
        manifest.push_back(std::move(*entry));
    }
    return manifest;
}

std::uint64_t installed_size(std::span<const ManifestEntry> manifest) noexcept {
    std::uint64_t total = 0;
    for (const ManifestEntry& entry : manifest) {
        total += entry.size;
    }
    return total;
}

} // namespace kpb::package
