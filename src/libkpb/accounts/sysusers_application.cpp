// SPDX-License-Identifier: GPL-3.0-or-later
#include "accounts/sysusers_application.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <tuple>
#include <utility>

#include "core/number_parsing.hpp"

namespace kpb::accounts {

namespace {

std::unexpected<core::Error> id_conflict(const std::string& name, std::uint32_t id) {
    return std::unexpected(
        core::Error(core::ErrorCode::AccountsIdConflict, {name, std::to_string(id)}));
}

std::unexpected<core::Error> exhausted(const std::string& name) {
    return std::unexpected(core::Error(core::ErrorCode::AccountsIdsExhausted, {name}));
}

/// An inclusive range of IDs.
struct IdRange {
    std::uint32_t minimum;
    std::uint32_t maximum;
};

/// The highest ID of `range` for which `is_used` is false.
template <typename IsUsed>
std::optional<std::uint32_t> highest_free(IdRange range, IsUsed is_used) {
    const auto [minimum, maximum] = range;
    for (std::uint64_t candidate = maximum; candidate >= minimum; --candidate) {
        if (!is_used(static_cast<std::uint32_t>(candidate))) {
            return static_cast<std::uint32_t>(candidate);
        }
        if (candidate == 0) {
            break;
        }
    }
    return std::nullopt;
}

std::optional<std::uint32_t> free_gid(const AccountFiles& files, const SystemIdRanges& ranges) {
    return highest_free({.minimum = ranges.gid_min, .maximum = ranges.gid_max},
                        [&](std::uint32_t gid) { return files.is_gid_used(gid); });
}

std::optional<std::uint32_t> free_uid(const AccountFiles& files, const SystemIdRanges& ranges) {
    return highest_free({.minimum = ranges.uid_min, .maximum = ranges.uid_max},
                        [&](std::uint32_t uid) { return files.is_uid_used(uid); });
}

/// The highest number free as both a UID and a GID, in both ranges (D96).
std::optional<std::uint32_t> free_shared_id(const AccountFiles& files,
                                            const SystemIdRanges& ranges) {
    const std::uint32_t minimum = std::max(ranges.uid_min, ranges.gid_min);
    const std::uint32_t maximum = std::min(ranges.uid_max, ranges.gid_max);
    if (minimum > maximum) {
        return std::nullopt;
    }
    return highest_free({.minimum = minimum, .maximum = maximum}, [&](std::uint32_t id) {
        return files.is_uid_used(id) || files.is_gid_used(id);
    });
}

core::Expected<void> create_group(AccountFiles& files, const SysusersEntry& entry,
                                  const SystemIdRanges& ranges) {
    if (files.has_group(entry.name)) {
        return {}; // D97
    }
    if (entry.id) {
        if (files.is_gid_used(*entry.id)) {
            return id_conflict(entry.name, *entry.id);
        }
        files.add_group(entry.name, *entry.id);
        return {};
    }
    const auto gid = free_gid(files, ranges);
    if (!gid) {
        return exhausted(entry.name);
    }
    files.add_group(entry.name, *gid);
    return {};
}

/// The GID of the group named in "N:group", by name or by number.
core::Expected<std::uint32_t> declared_primary_gid(const AccountFiles& files,
                                                   const SysusersEntry& entry,
                                                   const std::string& group) {
    if (const auto number = core::parse_decimal_uint64(group)) {
        const auto gid = static_cast<std::uint32_t>(*number);
        if (files.group_name_of(gid)) {
            return gid;
        }
    } else if (const auto gid = files.gid_of(group)) {
        return *gid;
    }
    return std::unexpected(core::Error(core::ErrorCode::AccountsUnknownGroup, {entry.name, group}));
}

/// The primary GID of a user whose group already exists: the one named in
/// "N:group", or else the group with the user's own name.
core::Expected<std::uint32_t> existing_primary_gid(const AccountFiles& files,
                                                   const SysusersEntry& entry) {
    if (entry.primary_group) {
        return declared_primary_gid(files, entry, *entry.primary_group);
    }
    if (const auto gid = files.gid_of(entry.name)) {
        return *gid;
    }
    return std::unexpected(
        core::Error(core::ErrorCode::AccountsUnknownGroup, {entry.name, entry.name}));
}

/// The UID and GID of a new user whose same-name group does not exist yet.
core::Expected<std::pair<std::uint32_t, std::uint32_t>>
ids_with_new_group(const AccountFiles& files, const SysusersEntry& entry,
                   const SystemIdRanges& ranges) {
    if (entry.id) {
        // A fixed UID: the group gets the same number if it is free (D96).
        if (!files.is_gid_used(*entry.id)) {
            return std::pair(*entry.id, *entry.id);
        }
        const auto gid = free_gid(files, ranges);
        if (!gid) {
            return exhausted(entry.name);
        }
        return std::pair(*entry.id, *gid);
    }
    if (const auto shared = free_shared_id(files, ranges)) {
        return std::pair(*shared, *shared);
    }
    const auto uid = free_uid(files, ranges);
    const auto gid = free_gid(files, ranges);
    if (!uid || !gid) {
        return exhausted(entry.name);
    }
    return std::pair(*uid, *gid);
}

core::Expected<void> create_user(AccountFiles& files, const SysusersEntry& entry,
                                 const SystemIdRanges& ranges) {
    if (files.has_user(entry.name)) {
        return {}; // D97
    }
    if (entry.id && files.is_uid_used(*entry.id)) {
        return id_conflict(entry.name, *entry.id);
    }

    std::uint32_t uid = 0;
    std::uint32_t gid = 0;
    const bool needs_group = !entry.primary_group && !files.has_group(entry.name);
    if (needs_group) {
        const auto ids = ids_with_new_group(files, entry, ranges);
        if (!ids) {
            return std::unexpected(ids.error());
        }
        std::tie(uid, gid) = *ids;
        files.add_group(entry.name, gid);
    } else {
        const auto primary = existing_primary_gid(files, entry);
        if (!primary) {
            return std::unexpected(primary.error());
        }
        gid = *primary;
        const auto chosen = entry.id ? entry.id : free_uid(files, ranges);
        if (!chosen) {
            return exhausted(entry.name);
        }
        uid = *chosen;
    }

    files.add_user(entry.name, uid, gid, entry.gecos, entry.home, entry.shell);
    return {};
}

core::Expected<void> add_membership(AccountFiles& files, const SysusersEntry& entry) {
    if (!files.uid_of(entry.name)) {
        return std::unexpected(
            core::Error(core::ErrorCode::AccountsUnknownUser, {entry.name, entry.member_of}));
    }
    if (!files.has_group(entry.member_of)) {
        return std::unexpected(
            core::Error(core::ErrorCode::AccountsUnknownGroup, {entry.name, entry.member_of}));
    }
    files.add_member(entry.member_of, entry.name);
    return {};
}

} // namespace

core::Expected<void> apply_sysusers(AccountFiles& files, std::span<const SysusersEntry> entries,
                                    const SystemIdRanges& ranges) {
    for (const SysusersEntry& entry : entries) {
        if (entry.type == SysusersType::Group) {
            if (auto created = create_group(files, entry, ranges); !created) {
                return created;
            }
        }
    }
    for (const SysusersEntry& entry : entries) {
        if (entry.type == SysusersType::User) {
            if (auto created = create_user(files, entry, ranges); !created) {
                return created;
            }
        }
    }
    for (const SysusersEntry& entry : entries) {
        if (entry.type == SysusersType::Member) {
            if (auto added = add_membership(files, entry); !added) {
                return added;
            }
        }
    }
    return {};
}

} // namespace kpb::accounts
