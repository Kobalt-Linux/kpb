// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "version/constraint.hpp"

namespace kpb::db {
class Database;
} // namespace kpb::db

namespace kpb::build {

/// The packages installed on the system that builds (D130), opened read-only
/// (D12). A system without a database has nothing installed.
class InstalledPackages {
public:
    [[nodiscard]] static core::Expected<InstalledPackages> open(const std::filesystem::path& root);

    ~InstalledPackages();
    InstalledPackages(InstalledPackages&&) noexcept;
    InstalledPackages& operator=(InstalledPackages&&) noexcept;
    InstalledPackages(const InstalledPackages&) = delete;
    InstalledPackages& operator=(const InstalledPackages&) = delete;

    /// Whether an installed package satisfies `constraint`, by name or by
    /// provides (docs/spec/versoes.md, "Satisfação").
    [[nodiscard]] core::Expected<bool> satisfies(const version::Constraint& constraint);

    /// The constraints that nothing installed satisfies, as text, in order.
    [[nodiscard]] core::Expected<std::vector<std::string>>
    missing(std::span<const version::Constraint> constraints);

private:
    explicit InstalledPackages(std::unique_ptr<db::Database> database) noexcept;

    std::unique_ptr<db::Database> database_; ///< Null without a database.
};

} // namespace kpb::build
