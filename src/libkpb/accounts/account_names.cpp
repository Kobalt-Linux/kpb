// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/account_names.hpp"

#include <cerrno>
#include <fstream>
#include <limits>
#include <sstream>
#include <utility>

#include "core/number_parsing.hpp"
#include "core/text_lines.hpp"

namespace kpb::accounts {

namespace {

constexpr std::string_view root_name = "root";

/// "name:x:id:..." gives the name and the third field.
std::optional<std::pair<std::string_view, std::uint32_t>> name_and_id(std::string_view line) {
    const auto first = line.find(':');
    const auto second = first == std::string_view::npos ? first : line.find(':', first + 1);
    if (second == std::string_view::npos) {
        return std::nullopt;
    }
    const auto third = line.find(':', second + 1);
    const auto id = core::parse_decimal_uint64(
        line.substr(second + 1, third == std::string_view::npos ? third : third - second - 1));
    if (first == 0 || !id || *id > std::numeric_limits<std::uint32_t>::max()) {
        return std::nullopt;
    }
    return std::pair(line.substr(0, first), static_cast<std::uint32_t>(*id));
}

/// The IDs of one file by name. The first line of a name wins, as in getpwnam.
core::Expected<std::map<std::string, std::uint32_t, std::less<>>>
read_ids(const std::filesystem::path& file) {
    std::map<std::string, std::uint32_t, std::less<>> ids;
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        return ids;
    }
    std::ifstream stream(file, std::ios::binary);
    if (!stream) {
        return std::unexpected(
            core::Error(core::ErrorCode::FileReadFailed, {file.string(), std::to_string(errno)}));
    }
    std::ostringstream contents;
    contents << stream.rdbuf();
    const std::string text = contents.str();
    for (const std::string_view line : core::split_lines(text)) {
        if (const auto entry = name_and_id(line)) {
            ids.emplace(entry->first, entry->second);
        }
    }
    return ids;
}

std::optional<std::uint32_t> find_id(const std::map<std::string, std::uint32_t, std::less<>>& ids,
                                     std::string_view name) {
    if (const auto found = ids.find(name); found != ids.end()) {
        return found->second;
    }
    return name == root_name ? std::optional<std::uint32_t>(0) : std::nullopt;
}

} // namespace

core::Expected<AccountNames> AccountNames::load(const std::filesystem::path& etc_directory) {
    auto uids = read_ids(etc_directory / "passwd");
    if (!uids) {
        return std::unexpected(uids.error());
    }
    auto gids = read_ids(etc_directory / "group");
    if (!gids) {
        return std::unexpected(gids.error());
    }
    return AccountNames(std::move(*uids), std::move(*gids));
}

std::optional<std::uint32_t> AccountNames::uid_of(std::string_view user) const {
    return find_id(uids_, user);
}

std::optional<std::uint32_t> AccountNames::gid_of(std::string_view group) const {
    return find_id(gids_, group);
}

AccountNames::AccountNames(IdMap uids, IdMap gids) noexcept
    : uids_(std::move(uids)), gids_(std::move(gids)) {}

} // namespace kpb::accounts
