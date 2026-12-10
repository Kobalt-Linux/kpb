// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/system_id_ranges.hpp"

#include <limits>
#include <sstream>
#include <string>

#include "core/number_parsing.hpp"

namespace kpb::accounts {

namespace {

std::unexpected<core::Error> invalid(const std::string& key, const std::string& value) {
    return std::unexpected(core::Error(core::ErrorCode::LoginDefsInvalid, {key, value}));
}

/// The field of `ranges` that a login.defs key sets, if it is one of ours.
std::uint32_t* field_for(SystemIdRanges& ranges, const std::string& key) noexcept {
    if (key == "SYS_UID_MIN") {
        return &ranges.uid_min;
    }
    if (key == "SYS_UID_MAX") {
        return &ranges.uid_max;
    }
    if (key == "SYS_GID_MIN") {
        return &ranges.gid_min;
    }
    if (key == "SYS_GID_MAX") {
        return &ranges.gid_max;
    }
    return nullptr;
}

} // namespace

core::Expected<SystemIdRanges> read_system_id_ranges(const fs::RootDirectory& root) {
    SystemIdRanges ranges;
    auto text = fs::read_text_below(root, "etc/login.defs");
    if (!text) {
        return std::unexpected(text.error());
    }
    if (!*text) {
        return ranges;
    }
    std::istringstream file(**text);

    std::string line;
    while (std::getline(file, line)) {
        std::istringstream words(line);
        std::string key;
        std::string value;
        if (!(words >> key) || key.starts_with('#')) {
            continue;
        }
        std::uint32_t* field = field_for(ranges, key);
        if (field == nullptr) {
            continue;
        }
        words >> value;
        const auto number = core::parse_decimal_uint64(value);
        if (!number || *number > std::numeric_limits<std::uint32_t>::max() - 1) {
            return invalid(key, value);
        }
        *field = static_cast<std::uint32_t>(*number);
    }

    if (ranges.uid_min > ranges.uid_max) {
        return invalid("SYS_UID_MIN", std::to_string(ranges.uid_min));
    }
    if (ranges.gid_min > ranges.gid_max) {
        return invalid("SYS_GID_MIN", std::to_string(ranges.gid_min));
    }
    return ranges;
}

} // namespace kpb::accounts
