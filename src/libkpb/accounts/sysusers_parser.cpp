// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/sysusers_parser.hpp"

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>

#include "core/account_name.hpp"
#include "core/number_parsing.hpp"
#include "core/text_lines.hpp"
#include "core/utf8.hpp"

namespace kpb::accounts {

namespace {

constexpr std::string_view unset = "-";
constexpr std::string_view default_home = "/";
constexpr std::string_view default_shell = "/usr/bin/nologin";

/// (uid_t)-1 means "no ID" to the kernel and can never be assigned.
constexpr std::uint64_t max_account_id = std::numeric_limits<std::uint32_t>::max() - 1;

/// Where errors point: the file and the 1-based line.
struct Location {
    std::string_view file;
    std::size_t line;

    [[nodiscard]] std::unexpected<core::Error> invalid_line() const {
        return std::unexpected(core::Error(core::ErrorCode::SysusersInvalidLine,
                                           {std::string(file), std::to_string(line)}));
    }
    [[nodiscard]] std::unexpected<core::Error> invalid_field(std::string_view field) const {
        return std::unexpected(
            core::Error(core::ErrorCode::SysusersInvalidField,
                        {std::string(file), std::to_string(line), std::string(field)}));
    }
};

bool is_blank(char character) noexcept {
    return character == ' ' || character == '\t';
}

/// Splits a line into fields separated by blanks, honouring double quotes.
/// Returns nothing for an unterminated quote.
std::optional<std::vector<std::string>> split_fields(std::string_view line) {
    std::vector<std::string> fields;
    std::size_t position = 0;
    while (true) {
        while (position < line.size() && is_blank(line[position])) {
            ++position;
        }
        if (position >= line.size()) {
            return fields;
        }
        if (line[position] == '"') {
            const std::size_t closing = line.find('"', position + 1);
            if (closing == std::string_view::npos) {
                return std::nullopt;
            }
            fields.emplace_back(line.substr(position + 1, closing - position - 1));
            position = closing + 1;
            continue;
        }
        const std::size_t start = position;
        while (position < line.size() && !is_blank(line[position])) {
            ++position;
        }
        fields.emplace_back(line.substr(start, position - start));
    }
}

std::optional<std::uint32_t> account_id_from(std::string_view text) noexcept {
    const auto value = core::parse_decimal_uint64(text);
    if (!value || *value > max_account_id) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(*value);
}

/// The field at `index`, or "-" when the line is shorter.
std::string_view field_or_unset(const std::vector<std::string>& fields, std::size_t index) {
    return index < fields.size() ? std::string_view(fields[index]) : unset;
}

std::string value_or(std::string_view field, std::string_view fallback) {
    return std::string(field == unset ? fallback : field);
}

bool is_passwd_safe(std::string_view value) noexcept {
    return value.find(':') == std::string_view::npos && !core::has_control_character(value) &&
           core::is_valid_utf8(value);
}

bool is_valid_group_reference(std::string_view group) noexcept {
    return core::is_valid_account_name(group) || account_id_from(group).has_value();
}

/// Reads the ID field of a u or g line: "-", "N" or, for u only, "N:group".
core::Expected<void> read_id(std::string_view text, SysusersEntry& entry, const Location& at) {
    if (text == unset) {
        return {};
    }
    const std::size_t colon = text.find(':');
    if (colon != std::string_view::npos && entry.type == SysusersType::User) {
        const std::string_view group = text.substr(colon + 1);
        if (!is_valid_group_reference(group)) {
            return at.invalid_field("id");
        }
        entry.primary_group = std::string(group);
        text = text.substr(0, colon);
    }
    // A path in place of the ID is not supported (D96), nor is anything else.
    entry.id = account_id_from(text);
    if (!entry.id) {
        return at.invalid_field("id");
    }
    return {};
}

core::Expected<SysusersEntry> read_entry(SysusersType type, const std::vector<std::string>& fields,
                                         const Location& at) {
    SysusersEntry entry;
    entry.type = type;
    entry.name = std::string(field_or_unset(fields, 1));
    if (!core::is_valid_account_name(entry.name)) {
        return at.invalid_field("name");
    }

    if (type == SysusersType::Member) {
        entry.member_of = std::string(field_or_unset(fields, 2));
        if (!core::is_valid_account_name(entry.member_of)) {
            return at.invalid_field("group");
        }
        return entry;
    }

    if (auto id = read_id(field_or_unset(fields, 2), entry, at); !id) {
        return std::unexpected(id.error());
    }
    if (type == SysusersType::User) {
        entry.gecos = value_or(field_or_unset(fields, 3), "");
        entry.home = value_or(field_or_unset(fields, 4), default_home);
        entry.shell = value_or(field_or_unset(fields, 5), default_shell);
        // These go into passwd verbatim: a ":" or a line break would corrupt it.
        if (!is_passwd_safe(entry.gecos)) {
            return at.invalid_field("gecos");
        }
        if (!is_passwd_safe(entry.home)) {
            return at.invalid_field("home");
        }
        if (!is_passwd_safe(entry.shell)) {
            return at.invalid_field("shell");
        }
    }
    return entry;
}

std::optional<SysusersType> type_from(std::string_view text) noexcept {
    if (text == "u") {
        return SysusersType::User;
    }
    if (text == "g") {
        return SysusersType::Group;
    }
    if (text == "m") {
        return SysusersType::Member;
    }
    return std::nullopt;
}

bool is_comment_or_blank(std::string_view line) noexcept {
    const std::size_t first = line.find_first_not_of(" \t");
    return first == std::string_view::npos || line[first] == '#';
}

} // namespace

core::Expected<SysusersFile> parse_sysusers(const SysusersSource& source) {
    const std::string_view file_name = source.file_name;
    SysusersFile result;
    const std::vector<std::string_view> lines = core::split_lines(source.text);

    for (std::size_t index = 0; index < lines.size(); ++index) {
        const Location at{.file = file_name, .line = index + 1};
        if (is_comment_or_blank(lines[index])) {
            continue;
        }
        const auto fields = split_fields(lines[index]);
        if (!fields || fields->size() < 2) {
            return at.invalid_line();
        }

        const auto type = type_from(fields->front());
        if (!type) {
            result.warnings.emplace_back(core::WarningCode::SysusersUnsupportedLine,
                                         std::vector<std::string>{std::string(file_name),
                                                                  std::to_string(at.line),
                                                                  fields->front()});
            continue;
        }
        auto entry = read_entry(*type, *fields, at);
        if (!entry) {
            return std::unexpected(entry.error());
        }
        result.entries.push_back(std::move(*entry));
    }
    return result;
}

} // namespace kpb::accounts
