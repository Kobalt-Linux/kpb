// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

namespace kpb::transaction {

/// The machine KPB runs on, as uname(2) reports it ("x86_64", "aarch64").
[[nodiscard]] std::string host_architecture();

/// Whether a package built for `package_arch` can be installed here (D104):
/// "any" always can; otherwise it must be the machine's architecture.
[[nodiscard]] bool is_installable_architecture(const std::string& package_arch,
                                               const std::string& machine);

} // namespace kpb::transaction
