// SPDX-License-Identifier: GPL-3.0-or-later
#include "fetch/cache_cleaning.hpp"

#include <algorithm>
#include <string_view>

#include "package/package_file_name.hpp"

namespace kpb::fetch {

namespace {

constexpr std::string_view log_extension = ".log";
constexpr std::string_view part_extension = ".part";
constexpr std::size_t sha256_hex_length = 64;

bool is_regular_file(const std::filesystem::directory_entry& entry) {
    std::error_code error;
    return entry.is_regular_file(error) && !entry.is_symlink(error);
}

bool is_real_directory(const std::filesystem::directory_entry& entry) {
    std::error_code error;
    return entry.is_directory(error) && !entry.is_symlink(error);
}

/// A source directory is named by the SHA-256 of its file (D124).
bool is_source_directory_name(std::string_view name) {
    return name.size() == sha256_hex_length &&
           std::ranges::all_of(name, [](char character) {
               return (character >= '0' && character <= '9') ||
                      (character >= 'a' && character <= 'f');
           });
}

/// "<package file>" for a package, or the package file of "<base>.log".
std::string package_of(std::string_view name) {
    if (name.ends_with(log_extension)) {
        name.remove_suffix(log_extension.size());
        return std::string(name) + std::string(package::package_extension);
    }
    return std::string(name);
}

std::uint64_t size_of(const std::filesystem::directory_entry& entry) {
    std::error_code error;
    const auto size = entry.file_size(error);
    return error ? 0 : size;
}

/// The total size of a directory and whether it holds a .part file.
std::pair<std::uint64_t, bool> scan(const std::filesystem::path& directory) {
    std::uint64_t bytes = 0;
    bool has_part = false;
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator walk(directory, error), end;
         !error && walk != end; walk.increment(error)) {
        has_part = has_part || walk->path().filename().string().ends_with(part_extension);
        if (is_regular_file(*walk)) {
            bytes += size_of(*walk);
        }
    }
    return {bytes, has_part};
}

void plan_packages(const CacheCleanRequest& request, const std::filesystem::path& cache,
                   std::vector<CacheEntry>& entries) {
    std::error_code error;
    for (std::filesystem::directory_iterator walk(cache, error), end;
         !error && walk != end; walk.increment(error)) {
        const std::string name = walk->path().filename().string();
        const bool known = name.ends_with(package::package_extension) ||
                           name.ends_with(log_extension);
        if (!known || !is_regular_file(*walk)) {
            continue;
        }
        if (!request.all && request.installed_packages.contains(package_of(name))) {
            continue;
        }
        entries.push_back({.path = walk->path(), .bytes = size_of(*walk)});
    }
}

void plan_sources(const CacheCleanRequest& request, std::vector<CacheEntry>& entries) {
    std::error_code error;
    for (std::filesystem::directory_iterator walk(request.source_cache, error), end;
         !error && walk != end; walk.increment(error)) {
        if (!is_real_directory(*walk) ||
            !is_source_directory_name(walk->path().filename().string())) {
            continue;
        }
        const auto [bytes, has_part] = scan(walk->path());
        if (!has_part) {
            entries.push_back({.path = walk->path(), .bytes = bytes});
        }
    }
}

} // namespace

std::vector<CacheEntry> plan_cache_cleaning(const CacheCleanRequest& request) {
    // Packages first, then sources, each in name order.
    std::vector<CacheEntry> entries;
    if (request.package_cache) {
        plan_packages(request, *request.package_cache, entries);
        std::ranges::sort(entries, {}, &CacheEntry::path);
    }
    const auto sources_start = static_cast<std::ptrdiff_t>(entries.size());
    plan_sources(request, entries);
    std::ranges::sort(entries.begin() + sources_start, entries.end(), {}, &CacheEntry::path);
    return entries;
}

std::vector<core::Warning> remove_cache_entries(const std::vector<CacheEntry>& entries) {
    std::vector<core::Warning> warnings;
    for (const CacheEntry& entry : entries) {
        std::error_code error;
        // remove_all does not follow symlinks inside the directory.
        std::filesystem::remove_all(entry.path, error);
        if (error) {
            warnings.emplace_back(core::WarningCode::CacheEntryNotRemoved,
                                  std::vector<std::string>{entry.path.string(),
                                                           std::to_string(error.value())});
        }
    }
    return warnings;
}

} // namespace kpb::fetch
