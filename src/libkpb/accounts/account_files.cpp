// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/account_files.hpp"

#include <array>
#include <cerrno>
#include <fstream>
#include <limits>
#include <sstream>
#include <utility>

#include "core/number_parsing.hpp"
#include "core/text_lines.hpp"
#include "fs/atomic_write.hpp"

namespace kpb::accounts {

namespace {

constexpr std::string_view root_name = "root";
constexpr mode_t public_file_mode = 0644; // passwd, group (D98)
constexpr mode_t secret_file_mode = 0600; // shadow, gshadow (D98)

std::vector<std::string_view> split(std::string_view text, char separator) {
    std::vector<std::string_view> parts;
    std::size_t start = 0;
    while (true) {
        const std::size_t end = text.find(separator, start);
        parts.push_back(text.substr(start, end == std::string_view::npos ? end : end - start));
        if (end == std::string_view::npos) {
            return parts;
        }
        start = end + 1;
    }
}

std::optional<std::uint32_t> id_from(std::string_view text) {
    const auto value = core::parse_decimal_uint64(text);
    if (!value || *value > std::numeric_limits<std::uint32_t>::max()) {
        return std::nullopt;
    }
    return static_cast<std::uint32_t>(*value);
}

/// The lines of a file, or none if it does not exist.
core::Expected<std::pair<std::vector<std::string>, bool>>
read_lines(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        return std::pair(std::vector<std::string>{}, false);
    }
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileReadFailed, {file.string(), std::to_string(errno)}));
    }
    std::ostringstream contents;
    contents << stream.rdbuf();
    const std::string text = contents.str();

    std::vector<std::string> lines;
    for (const std::string_view line : core::split_lines(text)) {
        lines.emplace_back(line);
    }
    return std::pair(std::move(lines), true);
}

/// Replaces field `index` of a ':'-separated line.
std::string with_field(std::string_view line, std::size_t index, std::string_view value) {
    std::vector<std::string_view> fields = split(line, ':');
    while (fields.size() <= index) {
        fields.emplace_back();
    }
    fields[index] = value;
    std::string result;
    for (std::size_t position = 0; position < fields.size(); ++position) {
        if (position > 0) {
            result += ':';
        }
        result += fields[position];
    }
    return result;
}

/// Appends `user` to a comma-separated member list, unless it is already there.
std::optional<std::string> with_member(std::string_view members, const std::string& user) {
    const std::vector<std::string_view> current =
        members.empty() ? std::vector<std::string_view>{} : split(members, ',');
    for (const std::string_view member : current) {
        if (member == user) {
            return std::nullopt;
        }
    }
    return members.empty() ? user : std::string(members) + ',' + user;
}

std::string joined(const std::vector<std::string>& lines) {
    std::string text;
    for (const std::string& line : lines) {
        text += line;
        text += '\n';
    }
    return text;
}

} // namespace

AccountFiles::AccountFiles(std::filesystem::path etc_directory)
    : etc_directory_(std::move(etc_directory)) {}

core::Expected<AccountFiles> AccountFiles::load(const std::filesystem::path& etc_directory) {
    AccountFiles files(etc_directory);
    const std::array<std::pair<LineFile*, std::string_view>, 4> sources = {{
        {&files.passwd_, "passwd"},
        {&files.group_, "group"},
        {&files.shadow_, "shadow"},
        {&files.gshadow_, "gshadow"},
    }};
    for (const auto& [target, name] : sources) {
        target->path = etc_directory / name;
        auto read = read_lines(target->path);
        if (!read) {
            return std::unexpected(read.error());
        }
        target->lines = std::move(read->first);
        target->existed = read->second;
    }
    files.index_passwd();
    files.index_group();
    files.index_gshadow();
    return files;
}

void AccountFiles::index_passwd() {
    for (const std::string& line : passwd_.lines) {
        const auto fields = split(line, ':');
        if (fields.size() < 7) {
            continue; // kept as it is, but not understood
        }
        if (const auto uid = id_from(fields[2])) {
            uids_by_user_.emplace(std::string(fields[0]), *uid);
            used_uids_.insert(*uid);
        }
    }
}

void AccountFiles::index_group() {
    for (std::size_t index = 0; index < group_.lines.size(); ++index) {
        const auto fields = split(group_.lines[index], ':');
        if (fields.size() < 4) {
            continue;
        }
        if (const auto gid = id_from(fields[2])) {
            groups_.emplace(std::string(fields[0]), GroupRecord{.gid = *gid, .line = index});
            used_gids_.insert(*gid);
        }
    }
}

void AccountFiles::index_gshadow() {
    for (std::size_t index = 0; index < gshadow_.lines.size(); ++index) {
        const auto fields = split(gshadow_.lines[index], ':');
        if (fields.size() >= 4) {
            gshadow_lines_.emplace(std::string(fields[0]), index);
        }
    }
}

std::optional<std::uint32_t> AccountFiles::uid_of(std::string_view name) const {
    if (const auto found = uids_by_user_.find(name); found != uids_by_user_.end()) {
        return found->second;
    }
    return name == root_name ? std::optional<std::uint32_t>(0) : std::nullopt;
}

std::optional<std::uint32_t> AccountFiles::gid_of(std::string_view name) const {
    if (const auto found = groups_.find(name); found != groups_.end()) {
        return found->second.gid;
    }
    return name == root_name ? std::optional<std::uint32_t>(0) : std::nullopt;
}

bool AccountFiles::has_user(std::string_view name) const {
    return uids_by_user_.contains(name);
}

bool AccountFiles::has_group(std::string_view name) const {
    return groups_.contains(name);
}

bool AccountFiles::is_uid_used(std::uint32_t uid) const {
    return used_uids_.contains(uid);
}

bool AccountFiles::is_gid_used(std::uint32_t gid) const {
    return used_gids_.contains(gid);
}

std::optional<std::string> AccountFiles::group_name_of(std::uint32_t gid) const {
    for (const auto& [name, record] : groups_) {
        if (record.gid == gid) {
            return name;
        }
    }
    return std::nullopt;
}

void AccountFiles::add_user(const std::string& name, std::uint32_t uid, std::uint32_t gid,
                            const std::string& gecos, const std::string& home,
                            const std::string& shell) {
    passwd_.lines.push_back(name + ":x:" + std::to_string(uid) + ':' + std::to_string(gid) + ':' +
                            gecos + ':' + home + ':' + shell);
    passwd_.changed = true;
    // Locked, and no date of last change, so that nothing depends on the clock (D98).
    shadow_.lines.push_back(name + ":!*:::::::");
    shadow_.changed = true;

    uids_by_user_.emplace(name, uid);
    used_uids_.insert(uid);
}

void AccountFiles::add_group(const std::string& name, std::uint32_t gid) {
    groups_.emplace(name, GroupRecord{.gid = gid, .line = group_.lines.size()});
    group_.lines.push_back(name + ":x:" + std::to_string(gid) + ':');
    group_.changed = true;
    used_gids_.insert(gid);

    if (gshadow_.existed) {
        gshadow_lines_.emplace(name, gshadow_.lines.size());
        gshadow_.lines.push_back(name + ":!*::");
        gshadow_.changed = true;
    }
}

void AccountFiles::add_member(std::string_view group, const std::string& user) {
    const auto record = groups_.find(group);
    if (record == groups_.end()) {
        return;
    }
    std::string& line = group_.lines[record->second.line];
    if (const auto members = with_member(split(line, ':')[3], user)) {
        line = with_field(line, 3, *members);
        group_.changed = true;
    }

    if (const auto shadow_line = gshadow_lines_.find(group); shadow_line != gshadow_lines_.end()) {
        std::string& entry = gshadow_.lines[shadow_line->second];
        if (const auto members = with_member(split(entry, ':')[3], user)) {
            entry = with_field(entry, 3, *members);
            gshadow_.changed = true;
        }
    }
}

core::Expected<void> AccountFiles::save() const {
    const std::array<std::pair<const LineFile*, mode_t>, 4> targets = {{
        {&passwd_, public_file_mode},
        {&group_, public_file_mode},
        {&shadow_, secret_file_mode},
        {&gshadow_, secret_file_mode},
    }};
    for (const auto& [file, mode] : targets) {
        if (!file->changed) {
            continue;
        }
        if (auto written = fs::write_file_atomically(file->path, joined(file->lines), mode);
            !written) {
            return written;
        }
    }
    return {};
}

} // namespace kpb::accounts
