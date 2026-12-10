// SPDX-License-Identifier: GPL-3.0-or-later
#include "package_display.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <ctime>
#include <cwchar>
#include <format>

#include "i18n/translation.hpp"
#include "terminal.hpp"

namespace kpb::cli {

namespace {

using std::string_literals::operator""s;

constexpr std::string_view list_separator = "  ";

std::string joined(std::span<const std::string> values) {
    if (values.empty()) {
        return i18n::tr("None");
    }
    std::string text;
    for (const std::string& value : values) {
        text += (text.empty() ? "" : std::string(list_separator)) + value;
    }
    return text;
}

std::vector<std::string> constraint_texts(std::span<const version::Constraint> constraints) {
    std::vector<std::string> texts;
    texts.reserve(constraints.size());
    for (const version::Constraint& constraint : constraints) {
        texts.push_back(constraint.to_string());
    }
    return texts;
}

/// Optional dependencies, one per line: "name: reason".
std::string optional_text(std::span<const std::string> lines) {
    if (lines.empty()) {
        return i18n::tr("None");
    }
    std::string text;
    for (const std::string& line : lines) {
        text += (text.empty() ? "" : "\n") + line;
    }
    return text;
}

std::string optional_dependency_line(std::string_view name, std::string_view reason) {
    return reason.empty() ? std::string(name) : std::format("{}: {}", name, reason);
}

std::string relation_text(const db::RelationRecord& relation) {
    return relation.version ? relation.name + relation.op.value_or("") + *relation.version
                            : relation.name;
}

/// The relations of one kind, as text.
std::vector<std::string> relations_of(const db::PackageRecord& record, db::RelationKind kind) {
    std::vector<std::string> texts;
    for (const db::RelationRecord& relation : record.relations) {
        if (relation.kind != kind) {
            continue;
        }
        texts.push_back(kind == db::RelationKind::Optdepends
                            ? optional_dependency_line(relation_text(relation),
                                                       relation.note.value_or(""))
                            : relation_text(relation));
    }
    return texts;
}

/// Columns a text takes on the terminal: translated labels may not be ASCII.
std::size_t display_width(std::string_view text) {
    std::mbstate_t state{};
    std::size_t width = 0;
    while (!text.empty()) {
        wchar_t character = 0;
        const std::size_t used = std::mbrtowc(&character, text.data(), text.size(), &state);
        if (used == 0 || used > text.size()) { // NUL, invalid or incomplete: count bytes
            return width + text.size();
        }
        const int columns = ::wcwidth(character);
        width += columns > 0 ? static_cast<std::size_t>(columns) : 0;
        text.remove_prefix(used);
    }
    return width;
}

} // namespace

std::string version_text(std::int64_t epoch, std::string_view pkgver, std::int64_t pkgrel) {
    return epoch > 0 ? std::format("{}:{}-{}", epoch, pkgver, pkgrel)
                     : std::format("{}-{}", pkgver, pkgrel);
}

std::string time_text(std::int64_t unix_time) {
    const auto time = static_cast<std::time_t>(unix_time);
    std::tm local{};
    if (::localtime_r(&time, &local) == nullptr) {
        return std::to_string(unix_time);
    }
    std::array<char, 32> buffer{};
    const std::size_t length = std::strftime(buffer.data(), buffer.size(), "%Y-%m-%dT%H:%M:%S%z",
                                             &local);
    std::string text(buffer.data(), length);
    if (text.size() > 2) { // "-0300" becomes "-03:00", as ISO 8601 writes it
        text.insert(text.size() - 2, ":");
    }
    return text;
}

std::string size_text(std::uint64_t bytes) {
    constexpr std::array<std::string_view, 4> units = {"KiB", "MiB", "GiB", "TiB"};
    constexpr double step = 1024.0;
    if (bytes < 1024) {
        return std::format("{} B", bytes);
    }
    auto value = static_cast<double>(bytes) / step;
    std::size_t unit = 0;
    while (value >= step && unit + 1 < units.size()) {
        value /= step;
        ++unit;
    }
    return std::format("{:.1f} {}", value, units.at(unit));
}

std::vector<Field> package_fields(const package::PackageInfo& info) {
    std::vector<std::string> optional;
    optional.reserve(info.optdepends.size());
    for (const package::OptionalDependency& dependency : info.optdepends) {
        optional.push_back(optional_dependency_line(dependency.name, dependency.reason));
    }
    return {
        {.label = i18n::tr("Name"), .value = info.pkgname},
        {.label = i18n::tr("Version"), .value = info.version.to_string()},
        {.label = i18n::tr("Description"), .value = info.pkgdesc},
        {.label = i18n::tr("Architecture"), .value = info.arch},
        {.label = i18n::tr("URL"), .value = info.url.value_or(i18n::tr("None"))},
        {.label = i18n::tr("Licenses"), .value = joined(info.licenses)},
        {.label = i18n::tr("Depends on"), .value = joined(constraint_texts(info.depends))},
        {.label = i18n::tr("Optional deps"), .value = optional_text(optional)},
        {.label = i18n::tr("Provides"), .value = joined(constraint_texts(info.provides))},
        {.label = i18n::tr("Conflicts with"), .value = joined(constraint_texts(info.conflicts))},
        {.label = i18n::tr("Replaces"), .value = joined(constraint_texts(info.replaces))},
        {.label = i18n::tr("Backup files"), .value = joined(info.backups)},
        {.label = i18n::tr("Installed size"), .value = size_text(info.size)},
        {.label = i18n::tr("Packager"), .value = info.packager.value_or(i18n::tr("Unknown"))},
        {.label = i18n::tr("Build date"), .value = time_text(info.builddate)},
    };
}

std::vector<Field> package_fields(const db::PackageRecord& record) {
    using enum db::RelationKind;
    std::vector<std::string> backups;
    backups.reserve(record.backups.size());
    for (const db::BackupRecord& backup : record.backups) {
        backups.push_back("/"s + backup.path);
    }
    return {
        {.label = i18n::tr("Name"), .value = record.name},
        {.label = i18n::tr("Version"),
         .value = version_text(record.epoch, record.pkgver, record.pkgrel)},
        {.label = i18n::tr("Description"), .value = record.description},
        {.label = i18n::tr("Architecture"), .value = record.arch},
        {.label = i18n::tr("URL"), .value = record.url.value_or(i18n::tr("None"))},
        {.label = i18n::tr("Licenses"), .value = joined(record.licenses)},
        {.label = i18n::tr("Depends on"), .value = joined(relations_of(record, Depends))},
        {.label = i18n::tr("Optional deps"),
         .value = optional_text(relations_of(record, Optdepends))},
        {.label = i18n::tr("Provides"), .value = joined(relations_of(record, Provides))},
        {.label = i18n::tr("Conflicts with"), .value = joined(relations_of(record, Conflicts))},
        {.label = i18n::tr("Replaces"), .value = joined(relations_of(record, Replaces))},
        {.label = i18n::tr("Backup files"), .value = joined(backups)},
        {.label = i18n::tr("Installed size"),
         .value = size_text(static_cast<std::uint64_t>(record.installed_size))},
        {.label = i18n::tr("Packager"), .value = record.packager.value_or(i18n::tr("Unknown"))},
        {.label = i18n::tr("Build date"), .value = time_text(record.build_date)},
        {.label = i18n::tr("Install date"), .value = time_text(record.install_date)},
        {.label = i18n::tr("Install reason"),
         .value = record.reason == db::InstallReason::Explicit
                      ? i18n::tr("Explicitly installed")
                      : i18n::tr("Installed as a dependency")},
    };
}

void print_fields(std::span<const Field> fields) {
    std::size_t width = 0;
    for (const Field& field : fields) {
        width = std::max(width, display_width(field.label));
    }
    const std::string indent(width + 3, ' ');
    for (const Field& field : fields) {
        std::string line = field.label + std::string(width - display_width(field.label), ' ') +
                           " : ";
        for (const char character : field.value) {
            line += character;
            if (character == '\n') {
                line += indent;
            }
        }
        print_result(line);
    }
}

} // namespace kpb::cli
