// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "core/expected.hpp"
#include "fs/root_directory.hpp"

namespace kpb::accounts {

/// The user and group names of a root and their IDs, read from passwd and group
/// only: unlike AccountFiles, it needs no root to load, and never writes (D164).
/// As everywhere, the host's NSS is never asked (D15), and root is 0 (D31).
class AccountNames {
public:
    /// Loads <root>/etc/passwd and group, reached inside the root only (D181).
    /// A missing file counts as empty.
    [[nodiscard]] static core::Expected<AccountNames> load(const fs::RootDirectory& root);

    [[nodiscard]] std::optional<std::uint32_t> uid_of(std::string_view user) const;
    [[nodiscard]] std::optional<std::uint32_t> gid_of(std::string_view group) const;

private:
    using IdMap = std::map<std::string, std::uint32_t, std::less<>>;

    AccountNames(IdMap uids, IdMap gids) noexcept;

    IdMap uids_;
    IdMap gids_;
};

} // namespace kpb::accounts
