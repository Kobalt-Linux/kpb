// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "core/expected.hpp"
#include "fs/root_directory.hpp"

namespace kpb::accounts {

/// passwd, group, shadow and gshadow of one root, loaded into memory
/// (docs/spec/pacote.md, D15, D31, D98).
///
/// Existing lines are kept exactly as they are, including ones this class does
/// not understand: accounts are only ever added, and group member lists extended.
/// Names are resolved from these files only, never through the host's NSS (D15),
/// except root:root, which is built in (D31).
class AccountFiles {
public:
    /// Loads the files of <root>/etc, reached inside the root only (D15, D181).
    /// Missing files count as empty. `root` must outlive the object.
    [[nodiscard]] static core::Expected<AccountFiles> load(const fs::RootDirectory& root);

    /// UID of a user name; "root" is 0 even when passwd is empty (D31).
    [[nodiscard]] std::optional<std::uint32_t> uid_of(std::string_view name) const;
    /// GID of a group name; "root" is 0 even when group is empty (D31).
    [[nodiscard]] std::optional<std::uint32_t> gid_of(std::string_view name) const;

    /// Whether passwd has this user. Unlike uid_of, root is not assumed.
    [[nodiscard]] bool has_user(std::string_view name) const;
    /// Whether group has this group. Unlike gid_of, root is not assumed.
    [[nodiscard]] bool has_group(std::string_view name) const;
    [[nodiscard]] bool is_uid_used(std::uint32_t uid) const;
    [[nodiscard]] bool is_gid_used(std::uint32_t gid) const;
    [[nodiscard]] std::optional<std::string> group_name_of(std::uint32_t gid) const;

    /// Adds a user to passwd and a locked entry to shadow (D98).
    void add_user(const std::string& name, std::uint32_t uid, std::uint32_t gid,
                  const std::string& gecos, const std::string& home, const std::string& shell);
    /// Adds a group to group and, if gshadow exists, to gshadow.
    void add_group(const std::string& name, std::uint32_t gid);
    /// Adds `user` to the member list of an existing `group`, once.
    void add_member(std::string_view group, const std::string& user);

    /// Writes back every file that changed, atomically. New files get the modes of
    /// D98; existing ones keep theirs. gshadow is only written if it existed.
    [[nodiscard]] core::Expected<void> save() const;

private:
    /// The lines of one file, and whether it existed and changed.
    struct LineFile {
        std::string path; ///< Relative to the root.
        std::vector<std::string> lines;
        bool existed = false;
        bool changed = false;
    };

    struct GroupRecord {
        std::uint32_t gid = 0;
        std::size_t line = 0;
    };

    explicit AccountFiles(const fs::RootDirectory& root) noexcept;

    void index_passwd();
    void index_group();
    void index_gshadow();

    const fs::RootDirectory* root_;
    LineFile passwd_;
    LineFile group_;
    LineFile shadow_;
    LineFile gshadow_;

    std::map<std::string, std::uint32_t, std::less<>> uids_by_user_;
    std::map<std::string, GroupRecord, std::less<>> groups_;
    std::map<std::string, std::size_t, std::less<>> gshadow_lines_;
    std::set<std::uint32_t> used_uids_;
    std::set<std::uint32_t> used_gids_;
};

} // namespace kpb::accounts
