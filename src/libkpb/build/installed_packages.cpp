// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/installed_packages.hpp"

#include <optional>
#include <utility>

#include "db/database.hpp"
#include "db/database_paths.hpp"
#include "db/package_store.hpp"

namespace kpb::build {

namespace {

/// A provider without a version (a bare "provides = sh") only satisfies
/// constraints without one.
core::Expected<bool> provider_satisfies(const version::Constraint& constraint,
                                        const db::Provider& provider) {
    if (!provider.version) {
        return !constraint.version().has_value();
    }
    const auto policy = provider.is_the_package_itself ? version::PkgrelPolicy::Required
                                                       : version::PkgrelPolicy::Optional;
    return version::Version::parse(*provider.version, policy)
        .transform(
            [&](const version::Version& provided) { return constraint.is_satisfied_by(provided); });
}

} // namespace

InstalledPackages::InstalledPackages(std::unique_ptr<db::Database> database) noexcept
    : database_(std::move(database)) {}

InstalledPackages::~InstalledPackages() = default;
InstalledPackages::InstalledPackages(InstalledPackages&&) noexcept = default;
InstalledPackages& InstalledPackages::operator=(InstalledPackages&&) noexcept = default;

core::Expected<InstalledPackages> InstalledPackages::open(const std::filesystem::path& root) {
    auto database = db::Database::open_read_only(db::database_file(root));
    if (!database) {
        if (database.error().code() == core::ErrorCode::DatabaseNotFound) {
            return InstalledPackages(nullptr);
        }
        return std::unexpected(database.error());
    }
    return InstalledPackages(std::make_unique<db::Database>(std::move(*database)));
}

core::Expected<bool> InstalledPackages::satisfies(const version::Constraint& constraint) {
    if (!database_) {
        return false;
    }
    db::PackageStore store(*database_);
    const auto providers = store.find_providers(constraint.name());
    if (!providers) {
        return std::unexpected(providers.error());
    }
    for (const db::Provider& provider : *providers) {
        const auto satisfied = provider_satisfies(constraint, provider);
        if (!satisfied || *satisfied) {
            return satisfied;
        }
    }
    return false;
}

core::Expected<std::vector<std::string>>
InstalledPackages::missing(std::span<const version::Constraint> constraints) {
    std::vector<std::string> missing;
    for (const version::Constraint& constraint : constraints) {
        const auto satisfied = satisfies(constraint);
        if (!satisfied) {
            return std::unexpected(satisfied.error());
        }
        if (!*satisfied) {
            missing.push_back(constraint.to_string());
        }
    }
    return missing;
}

} // namespace kpb::build
