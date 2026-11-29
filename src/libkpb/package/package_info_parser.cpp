// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/package_info_parser.hpp"

#include <array>
#include <limits>
#include <set>
#include <span>
#include <string>
#include <utility>

#include "core/number_parsing.hpp"
#include "core/text_lines.hpp"
#include "package/field_rules.hpp"
#include "version/name_rules.hpp"

namespace kpb::package {

namespace {

constexpr std::string_view key_value_separator = " = ";

/// What has been read so far. Single-valued fields stay empty until their key
/// appears, so that missing keys can be reported at the end.
struct Draft {
    std::optional<std::string> pkgname;
    std::optional<version::Version> version;
    std::optional<std::string> pkgdesc;
    std::optional<std::string> url;
    std::optional<std::string> arch;
    std::optional<std::int64_t> builddate;
    std::optional<std::string> packager;
    std::optional<std::uint64_t> size;
    std::vector<std::string> licenses;
    std::vector<version::Constraint> depends;
    std::vector<OptionalDependency> optdepends;
    std::vector<version::Constraint> provides;
    std::vector<version::Constraint> conflicts;
    std::vector<version::Constraint> replaces;
    std::vector<std::string> backups;
};

/// Where a value came from, to build errors that point at it.
struct Field {
    std::size_t line;
    std::string_view key;
    std::string_view value;

    [[nodiscard]] std::unexpected<core::Error> invalid() const {
        return std::unexpected(
            core::Error(core::ErrorCode::PackageInfoInvalidValue,
                        {std::to_string(line), std::string(key), std::string(value)}));
    }
};

using Handler = core::Expected<void> (*)(Draft&, const Field&);

struct KeyRule {
    std::string_view key;
    bool repeats;
    Handler handle;
};

core::Expected<void> read_text(std::optional<std::string>& target, const Field& field) {
    if (!is_valid_single_line_text(field.value)) {
        return field.invalid();
    }
    target = std::string(field.value);
    return {};
}

core::Expected<void> read_constraint(std::vector<version::Constraint>& target, const Field& field) {
    auto constraint = version::Constraint::parse(field.value);
    if (!constraint) {
        return field.invalid();
    }
    target.push_back(std::move(*constraint));
    return {};
}

core::Expected<std::uint64_t> read_decimal(const Field& field) {
    const auto number = core::parse_decimal_uint64(field.value);
    if (!number) {
        return field.invalid();
    }
    return *number;
}

core::Expected<void> handle_pkgname(Draft& draft, const Field& field) {
    if (!version::is_valid_package_name(field.value)) {
        return field.invalid();
    }
    draft.pkgname = std::string(field.value);
    return {};
}

core::Expected<void> handle_pkgver(Draft& draft, const Field& field) {
    auto version = version::Version::parse(field.value, version::PkgrelPolicy::Required);
    if (!version) {
        return field.invalid();
    }
    draft.version = std::move(*version);
    return {};
}

core::Expected<void> handle_pkgdesc(Draft& draft, const Field& field) {
    return read_text(draft.pkgdesc, field);
}

core::Expected<void> handle_url(Draft& draft, const Field& field) {
    return read_text(draft.url, field);
}

core::Expected<void> handle_arch(Draft& draft, const Field& field) {
    if (!is_valid_arch(field.value)) {
        return field.invalid();
    }
    draft.arch = std::string(field.value);
    return {};
}

core::Expected<void> handle_builddate(Draft& draft, const Field& field) {
    const auto number = read_decimal(field);
    if (!number) {
        return std::unexpected(number.error());
    }
    if (*number > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max())) {
        return field.invalid();
    }
    draft.builddate = static_cast<std::int64_t>(*number);
    return {};
}

core::Expected<void> handle_packager(Draft& draft, const Field& field) {
    return read_text(draft.packager, field);
}

core::Expected<void> handle_size(Draft& draft, const Field& field) {
    const auto number = read_decimal(field);
    if (!number) {
        return std::unexpected(number.error());
    }
    draft.size = *number;
    return {};
}

core::Expected<void> handle_license(Draft& draft, const Field& field) {
    if (!is_valid_license_id(field.value)) {
        return field.invalid();
    }
    draft.licenses.emplace_back(field.value);
    return {};
}

core::Expected<void> handle_depend(Draft& draft, const Field& field) {
    return read_constraint(draft.depends, field);
}

core::Expected<void> handle_optdepend(Draft& draft, const Field& field) {
    constexpr std::string_view separator = ": ";
    const auto split = field.value.find(separator);
    if (split == std::string_view::npos) {
        return field.invalid();
    }
    const std::string_view name = field.value.substr(0, split);
    const std::string_view reason = field.value.substr(split + separator.size());
    if (!version::is_valid_relation_name(name) || !is_valid_single_line_text(reason)) {
        return field.invalid();
    }
    draft.optdepends.push_back({.name = std::string(name), .reason = std::string(reason)});
    return {};
}

core::Expected<void> handle_provide(Draft& draft, const Field& field) {
    auto constraint = version::Constraint::parse(field.value);
    // A provides entry names one version or none (D55).
    if (!constraint ||
        (constraint->op() && *constraint->op() != version::ConstraintOperator::Equal)) {
        return field.invalid();
    }
    draft.provides.push_back(std::move(*constraint));
    return {};
}

core::Expected<void> handle_conflict(Draft& draft, const Field& field) {
    return read_constraint(draft.conflicts, field);
}

core::Expected<void> handle_replace(Draft& draft, const Field& field) {
    return read_constraint(draft.replaces, field);
}

core::Expected<void> handle_backup(Draft& draft, const Field& field) {
    if (!is_valid_package_path(field.value)) {
        return field.invalid();
    }
    draft.backups.emplace_back(field.value);
    return {};
}

// "format" is handled apart: it must be the first line.
constexpr std::array<KeyRule, 15> key_rules = {{
    {.key = "pkgname", .repeats = false, .handle = handle_pkgname},
    {.key = "pkgver", .repeats = false, .handle = handle_pkgver},
    {.key = "pkgdesc", .repeats = false, .handle = handle_pkgdesc},
    {.key = "url", .repeats = false, .handle = handle_url},
    {.key = "arch", .repeats = false, .handle = handle_arch},
    {.key = "builddate", .repeats = false, .handle = handle_builddate},
    {.key = "packager", .repeats = false, .handle = handle_packager},
    {.key = "size", .repeats = false, .handle = handle_size},
    {.key = "license", .repeats = true, .handle = handle_license},
    {.key = "depend", .repeats = true, .handle = handle_depend},
    {.key = "optdepend", .repeats = true, .handle = handle_optdepend},
    {.key = "provide", .repeats = true, .handle = handle_provide},
    {.key = "conflict", .repeats = true, .handle = handle_conflict},
    {.key = "replace", .repeats = true, .handle = handle_replace},
    {.key = "backup", .repeats = true, .handle = handle_backup},
}};

const KeyRule* find_rule(std::string_view key) noexcept {
    for (const KeyRule& rule : key_rules) {
        if (rule.key == key) {
            return &rule;
        }
    }
    return nullptr;
}

std::unexpected<core::Error> error_at(core::ErrorCode code, std::size_t line,
                                      std::string_view key = {}) {
    std::vector<std::string> params = {std::to_string(line)};
    if (!key.empty()) {
        params.emplace_back(key);
    }
    return std::unexpected(core::Error(code, std::move(params)));
}

std::unexpected<core::Error> missing(std::string_view key) {
    return std::unexpected(core::Error(core::ErrorCode::PackageInfoMissingKey, {std::string(key)}));
}

/// Splits "key = value" at the first separator. Rejects anything else.
core::Expected<std::pair<std::string_view, std::string_view>> split_line(std::string_view line,
                                                                         std::size_t number) {
    const auto separator = line.find(key_value_separator);
    if (line.empty() || separator == std::string_view::npos || separator == 0 ||
        !is_valid_single_line_text(line)) {
        return error_at(core::ErrorCode::PackageInfoInvalidLine, number);
    }
    return std::pair(line.substr(0, separator),
                     line.substr(separator + key_value_separator.size()));
}

core::Expected<void> check_format_line(std::span<const std::string_view> lines) {
    if (lines.empty()) {
        return missing("format");
    }
    const auto first = split_line(lines.front(), 1);
    if (!first) {
        return std::unexpected(first.error());
    }
    const auto [key, value] = *first;
    if (key != "format") {
        return missing("format");
    }
    if (value != std::to_string(package_info_format)) {
        return std::unexpected(
            core::Error(core::ErrorCode::PackageInfoUnsupportedFormat, {std::string(value)}));
    }
    return {};
}

core::Expected<PackageInfo> assemble(Draft&& draft) {
    if (!draft.pkgname) {
        return missing("pkgname");
    }
    if (!draft.version) {
        return missing("pkgver");
    }
    if (!draft.pkgdesc) {
        return missing("pkgdesc");
    }
    if (!draft.arch) {
        return missing("arch");
    }
    if (!draft.builddate) {
        return missing("builddate");
    }
    if (!draft.size) {
        return missing("size");
    }
    if (draft.licenses.empty()) {
        return missing("license");
    }

    return PackageInfo{.pkgname = std::move(*draft.pkgname),
                       .version = std::move(*draft.version),
                       .pkgdesc = std::move(*draft.pkgdesc),
                       .url = std::move(draft.url),
                       .arch = std::move(*draft.arch),
                       .builddate = *draft.builddate,
                       .packager = std::move(draft.packager),
                       .size = *draft.size,
                       .licenses = std::move(draft.licenses),
                       .depends = std::move(draft.depends),
                       .optdepends = std::move(draft.optdepends),
                       .provides = std::move(draft.provides),
                       .conflicts = std::move(draft.conflicts),
                       .replaces = std::move(draft.replaces),
                       .backups = std::move(draft.backups)};
}

} // namespace

core::Expected<PackageInfo> parse_package_info(std::string_view text) {
    const std::vector<std::string_view> lines = core::split_lines(text);
    if (auto format = check_format_line(lines); !format) {
        return std::unexpected(format.error());
    }

    Draft draft;
    std::set<std::string_view, std::less<>> seen_single_keys;

    for (std::size_t index = 1; index < lines.size(); ++index) {
        const std::size_t number = index + 1;
        const auto split = split_line(lines[index], number);
        if (!split) {
            return std::unexpected(split.error());
        }
        const auto [key, value] = *split;

        if (key == "format") {
            return error_at(core::ErrorCode::PackageInfoDuplicateKey, number, key);
        }
        const KeyRule* rule = find_rule(key);
        if (rule == nullptr) {
            return error_at(core::ErrorCode::PackageInfoUnknownKey, number, key);
        }
        if (!rule->repeats && !seen_single_keys.insert(rule->key).second) {
            return error_at(core::ErrorCode::PackageInfoDuplicateKey, number, key);
        }
        if (auto handled = rule->handle(draft, {.line = number, .key = key, .value = value});
            !handled) {
            return std::unexpected(handled.error());
        }
    }

    return assemble(std::move(draft));
}

} // namespace kpb::package
