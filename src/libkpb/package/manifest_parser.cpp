// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/manifest_parser.hpp"

#include <array>
#include <cstddef>
#include <set>
#include <string>

#include "core/account_name.hpp"
#include "core/hex.hpp"
#include "core/number_parsing.hpp"
#include "core/text_lines.hpp"
#include "core/utf8.hpp"
#include "package/field_rules.hpp"

namespace kpb::package {

namespace {

constexpr std::size_t field_count = 8;
constexpr std::string_view empty_field = "-";
constexpr std::uint32_t symlink_mode = 0777;

/// The eight TAB-separated fields of a line, in order.
enum FieldIndex : std::uint8_t {
    TypeField,
    ModeField,
    OwnerField,
    GroupField,
    SizeField,
    ContentField, ///< SHA-256 for files, target for symlinks, "-" for directories.
    CapsField,
    PathField,
};

constexpr std::array<std::string_view, field_count> field_names = {
    "type", "mode", "owner", "group", "size", "content", "caps", "path"};

using Fields = std::array<std::string_view, field_count>;

std::unexpected<core::Error> invalid_line(std::size_t line) {
    return std::unexpected(
        core::Error(core::ErrorCode::ManifestInvalidLine, {std::to_string(line)}));
}

std::unexpected<core::Error> invalid_field(std::size_t line, FieldIndex field) {
    return std::unexpected(core::Error(core::ErrorCode::ManifestInvalidField,
                                       {std::to_string(line), std::string(field_names.at(field))}));
}

/// Splits a line into exactly eight fields.
std::optional<Fields> split_fields(std::string_view line) {
    Fields fields;
    std::size_t start = 0;
    for (std::size_t index = 0; index < field_count; ++index) {
        const std::size_t tab = line.find('\t', start);
        const bool is_last = index + 1 == field_count;
        if (is_last != (tab == std::string_view::npos)) {
            return std::nullopt; // too few or too many fields
        }
        fields.at(index) = line.substr(start, is_last ? std::string_view::npos : tab - start);
        start = tab + 1;
    }
    return fields;
}

std::optional<EntryType> entry_type_from(std::string_view text) noexcept {
    if (text == "f") {
        return EntryType::File;
    }
    if (text == "d") {
        return EntryType::Directory;
    }
    if (text == "l") {
        return EntryType::Symlink;
    }
    return std::nullopt; // includes the reserved 'h' (D24)
}

/// Exactly four octal digits (D82).
std::optional<std::uint32_t> mode_from(std::string_view text) noexcept {
    if (text.size() != 4) {
        return std::nullopt;
    }
    std::uint32_t mode = 0;
    for (const char digit : text) {
        if (digit < '0' || digit > '7') {
            return std::nullopt;
        }
        mode = (mode * 8) + static_cast<std::uint32_t>(digit - '0');
    }
    return mode;
}

bool is_valid_symlink_target(std::string_view target) noexcept {
    return !target.empty() && core::is_valid_utf8(target) && !core::has_control_character(target);
}

bool is_valid_caps_text(std::string_view caps) noexcept {
    return is_valid_single_line_text(caps) && caps.find(' ') == std::string_view::npos;
}

/// Reads the fields that depend on the entry type: content, size and caps.
core::Expected<void> read_type_specific_fields(ManifestEntry& entry, const Fields& fields,
                                               std::size_t line) {
    const bool is_file = entry.type == EntryType::File;
    const std::string_view content = fields[ContentField];
    const std::string_view caps = fields[CapsField];

    switch (entry.type) {
    case EntryType::File:
        entry.sha256 = core::sha256_from_hex(content);
        if (!entry.sha256) {
            return invalid_field(line, ContentField);
        }
        break;
    case EntryType::Directory:
        if (content != empty_field) {
            return invalid_field(line, ContentField);
        }
        break;
    case EntryType::Symlink:
        if (!is_valid_symlink_target(content)) {
            return invalid_field(line, ContentField);
        }
        entry.link_target = std::string(content);
        if (entry.mode != symlink_mode) {
            return invalid_field(line, ModeField);
        }
        break;
    }

    if (!is_file && entry.size != 0) {
        return invalid_field(line, SizeField);
    }

    if (caps != empty_field) {
        if (!is_file || !is_valid_caps_text(caps)) {
            return invalid_field(line, CapsField);
        }
        entry.caps = std::string(caps);
    }
    return {};
}

core::Expected<ManifestEntry> read_entry(std::string_view line_text, std::size_t line) {
    const auto fields = split_fields(line_text);
    if (!fields) {
        return invalid_line(line);
    }

    ManifestEntry entry;

    const auto type = entry_type_from((*fields)[TypeField]);
    if (!type) {
        return invalid_field(line, TypeField);
    }
    entry.type = *type;

    const auto mode = mode_from((*fields)[ModeField]);
    if (!mode) {
        return invalid_field(line, ModeField);
    }
    entry.mode = *mode;

    if (!core::is_valid_account_name((*fields)[OwnerField])) {
        return invalid_field(line, OwnerField);
    }
    entry.owner = std::string((*fields)[OwnerField]);

    if (!core::is_valid_account_name((*fields)[GroupField])) {
        return invalid_field(line, GroupField);
    }
    entry.group = std::string((*fields)[GroupField]);

    const auto size = core::parse_decimal_uint64((*fields)[SizeField]);
    if (!size) {
        return invalid_field(line, SizeField);
    }
    entry.size = *size;

    if (!is_valid_package_path((*fields)[PathField])) {
        return invalid_field(line, PathField);
    }
    entry.path = std::string((*fields)[PathField]);

    if (auto specific = read_type_specific_fields(entry, *fields, line); !specific) {
        return std::unexpected(specific.error());
    }
    return entry;
}

} // namespace

core::Expected<std::vector<ManifestEntry>> parse_manifest(std::string_view text) {
    std::vector<ManifestEntry> entries;
    std::set<std::string, std::less<>> directories;

    const std::vector<std::string_view> lines = core::split_lines(text);
    for (std::size_t index = 0; index < lines.size(); ++index) {
        const std::size_t line = index + 1;
        auto entry = read_entry(lines[index], line);
        if (!entry) {
            return std::unexpected(entry.error());
        }

        // Strictly increasing byte order also rules out duplicate paths (D53).
        if (!entries.empty() && entry->path <= entries.back().path) {
            return std::unexpected(
                core::Error(core::ErrorCode::ManifestOutOfOrder, {std::to_string(line)}));
        }

        // Byte order puts a parent before its contents, so it must already be known (D54).
        const std::string_view parent = parent_of(entry->path);
        if (!parent.empty() && !directories.contains(parent)) {
            return std::unexpected(core::Error(core::ErrorCode::ManifestMissingParent,
                                               {std::to_string(line), entry->path}));
        }

        if (entry->type == EntryType::Directory) {
            directories.insert(entry->path);
        }
        entries.push_back(std::move(*entry));
    }
    return entries;
}

} // namespace kpb::package
