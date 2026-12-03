// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/expected.hpp"
#include "db/database.hpp"
#include "db/dependent.hpp"
#include "db/install_reason.hpp"
#include "db/package_record.hpp"
#include "db/package_summary.hpp"
#include "db/provider.hpp"
#include "db/relation_kind.hpp"

namespace kpb::db {

/// The installed packages (docs/spec/banco-local.md).
///
/// Writing methods change the database but do not commit: the caller runs them
/// inside an SqlTransaction, so that a whole KPB transaction is one SQL
/// transaction. The store only records what it is told; deciding what is
/// allowed (conflicts, dependencies, reasons) belongs to the transaction module.
class PackageStore {
public:
    explicit PackageStore(Database& database) noexcept;

    // --- writing -----------------------------------------------------------

    /// Adds a package that is not installed yet.
    [[nodiscard]] core::Expected<void> insert(const PackageRecord& package);

    /// Replaces an installed package of the same name, keeping its id (D54).
    [[nodiscard]] core::Expected<void> replace(const PackageRecord& package);

    /// Removes a package and all of its rows.
    [[nodiscard]] core::Expected<void> remove(std::string_view name);

    /// Changes why a package is installed (`kpb mark`, D42).
    [[nodiscard]] core::Expected<void> set_reason(std::string_view name, InstallReason reason);

    // --- reading -----------------------------------------------------------

    /// The package with all its rows, or nothing if it is not installed.
    [[nodiscard]] core::Expected<std::optional<PackageRecord>> find(std::string_view name);

    /// Installed packages ordered by name, optionally only those installed for
    /// one reason (`kpb query --explicit` / `--deps`).
    [[nodiscard]] core::Expected<std::vector<PackageSummary>>
    list(std::optional<InstallReason> only = std::nullopt);

    /// Packages that own a path (`kpb owns`): at most one for a file or symlink,
    /// possibly several for a directory. Ordered by name.
    [[nodiscard]] core::Expected<std::vector<std::string>> owners_of(std::string_view path);

    /// Packages that answer to a name, by having it or providing it.
    [[nodiscard]] core::Expected<std::vector<Provider>> find_providers(std::string_view name);

    /// Packages whose depends list mentions a name, with the dependency as declared.
    [[nodiscard]] core::Expected<std::vector<Dependent>> find_dependents(std::string_view name);

    /// Packages whose conflicts list mentions a name, with the conflict as declared.
    [[nodiscard]] core::Expected<std::vector<Dependent>> find_conflicting(std::string_view name);

    /// Packages installed as dependencies that no other installed package depends
    /// on, by name or by anything they provide (`kpb query --orphans`, D79). Only
    /// direct requirements count, as in pacman. Ordered by name.
    [[nodiscard]] core::Expected<std::vector<std::string>> find_orphans();

private:
    [[nodiscard]] core::Expected<std::int64_t> require_id(std::string_view name);

    [[nodiscard]] core::Expected<std::vector<Dependent>>
    find_relations_naming(RelationKind kind, std::string_view name);

    SqliteConnection& connection_;
};

} // namespace kpb::db
