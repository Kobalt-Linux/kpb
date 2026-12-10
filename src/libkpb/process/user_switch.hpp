// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include <sys/types.h>

#include "core/expected.hpp"

namespace kpb::process {

/// The identity a privileged KPB hands work over to.
struct UserIds {
    uid_t uid = 0;
    gid_t gid = 0;
};

/// Looks a user up in the system's account database; nothing if it does not exist.
[[nodiscard]] std::optional<UserIds> find_user(std::string_view name);

/// Runs `work` in a child process that first gives up root for good
/// (docs/arquitetura.md, 2.2): setgroups(0, NULL), setresgid() and setresuid()
/// to `user`, then PR_SET_NO_NEW_PRIVS. If any step fails, `work` never runs.
///
/// When called as root, that child is the first process of a new PID namespace:
/// when it ends, the kernel kills every process it left behind, so nothing of
/// one build survives into the next (D33, D184). Where no namespace can be
/// made, the child kills every process of `user` before it ends instead.
///
/// Returns the bytes `work` returned. Fails with PrivilegeDropFailed if the
/// identity could not be changed, ProcessKilled if the child died by a signal,
/// and ProcessFailed if it ended in any other unexpected way.
[[nodiscard]] core::Expected<std::string> run_as_user(const UserIds& user,
                                                      const std::function<std::string()>& work);

} // namespace kpb::process
