// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/manifest_writer.hpp"

#include <format>

#include "core/hex.hpp"

namespace kpb::package {

namespace {

char type_letter(EntryType type) noexcept {
    switch (type) {
    case EntryType::File:
        return 'f';
    case EntryType::Directory:
        return 'd';
    case EntryType::Symlink:
        return 'l';
    }
    return '?';
}

/// The sixth field: hash for files, target for symlinks, "-" for directories.
std::string content_field(const ManifestEntry& entry) {
    if (entry.type == EntryType::File && entry.sha256) {
        return core::to_lowercase_hex(*entry.sha256);
    }
    if (entry.type == EntryType::Symlink && entry.link_target) {
        return *entry.link_target;
    }
    return "-";
}

} // namespace

std::string to_manifest_text(std::span<const ManifestEntry> entries) {
    std::string text;
    for (const ManifestEntry& entry : entries) {
        text += std::format("{}\t{:04o}\t{}\t{}\t{}\t{}\t{}\t{}\n", type_letter(entry.type),
                            entry.mode, entry.owner, entry.group, entry.size, content_field(entry),
                            entry.caps.value_or("-"), entry.path);
    }
    return text;
}

} // namespace kpb::package
