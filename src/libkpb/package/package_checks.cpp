// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_checks.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <string>
#include <string_view>

namespace kpb::package {

namespace {

constexpr std::array<std::string_view, 6> forbidden_directories = {
    "usr/local", "tmp", "var/tmp", "run", "var/run", "home"};

bool is_strictly_inside(std::string_view path, std::string_view directory) noexcept {
    return path.size() > directory.size() && path.starts_with(directory) &&
           path[directory.size()] == '/';
}

std::unexpected<core::Error> error_for(core::ErrorCode code, std::string_view path) {
    return std::unexpected(core::Error(code, {std::string(path)}));
}

} // namespace

core::Expected<void> check_forbidden_paths(std::span<const ManifestEntry> manifest) {
    for (const ManifestEntry& entry : manifest) {
        for (const std::string_view directory : forbidden_directories) {
            if (is_strictly_inside(entry.path, directory)) {
                return error_for(core::ErrorCode::PackageForbiddenPath, entry.path);
            }
        }
    }
    return {};
}

bool is_privileged(const ManifestEntry& entry) noexcept {
    constexpr std::uint32_t privilege_bits = 06000;
    return entry.type == EntryType::File && ((entry.mode & privilege_bits) != 0 || entry.caps);
}

bool is_root_only(std::string_view owner, std::uint32_t mode) noexcept {
    constexpr std::uint32_t written_by_others = 0022;
    return owner == "root" && (mode & written_by_others) == 0;
}

core::Expected<void> check_privileged_locations(std::span<const ManifestEntry> manifest) {
    std::map<std::string_view, const ManifestEntry*> directories;
    for (const ManifestEntry& entry : manifest) {
        if (entry.type == EntryType::Directory) {
            directories.emplace(entry.path, &entry);
        }
    }
    for (const ManifestEntry& entry : manifest) {
        if (!is_privileged(entry)) {
            continue;
        }
        // Every parent is in the manifest (D54).
        for (std::string_view parent = entry.path; parent.contains('/');) {
            parent = parent.substr(0, parent.rfind('/'));
            const auto found = directories.find(parent);
            if (found != directories.end() &&
                !is_root_only(found->second->owner, found->second->mode)) {
                return std::unexpected(core::Error(core::ErrorCode::PackagePrivilegedFileUnsafe,
                                                   {entry.path, std::string(parent)}));
            }
        }
    }
    return {};
}

core::Expected<void> check_backups(std::span<const ManifestEntry> manifest,
                                   std::span<const std::string> backups) {
    for (const std::string& backup : backups) {
        const bool is_regular_file = std::ranges::any_of(manifest, [&](const ManifestEntry& entry) {
            return entry.path == backup && entry.type == EntryType::File;
        });
        if (!is_regular_file) {
            return error_for(core::ErrorCode::PackageInvalidBackup, backup);
        }
    }
    return {};
}

} // namespace kpb::package
