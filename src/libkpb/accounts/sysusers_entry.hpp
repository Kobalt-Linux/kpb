// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace kpb::accounts {

/// The sysusers.d line types KPB applies (D15, D96).
enum class SysusersType : std::uint8_t {
    User,   ///< u
    Group,  ///< g
    Member, ///< m
};

/// One applicable line of a sysusers.d file, with "-" already replaced by the
/// defaults of D96: home "/", shell "/usr/bin/nologin", empty GECOS.
struct SysusersEntry {
    SysusersType type = SysusersType::User;
    std::string name;                         ///< User (u, m) or group (g).
    std::optional<std::uint32_t> id;          ///< Absent for "-".
    std::optional<std::string> primary_group; ///< u only, from "N:group".
    std::string gecos;                        ///< u only.
    std::string home;                         ///< u only.
    std::string shell;                        ///< u only.
    std::string member_of;                    ///< m only: the group.
};

} // namespace kpb::accounts
