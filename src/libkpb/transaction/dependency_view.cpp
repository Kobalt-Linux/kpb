// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/dependency_view.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "transaction/relation_conversion.hpp"

namespace kpb::transaction {

namespace {

/// A provider without a version (a bare "provides = sh") only satisfies
/// constraints without one.
bool version_satisfies(const version::Constraint& constraint,
                       const std::optional<version::Version>& provided) {
    if (!provided) {
        return !constraint.version().has_value();
    }
    return constraint.is_satisfied_by(*provided);
}

void add_once(std::vector<std::string>& names, const std::string& name) {
    if (std::ranges::find(names, name) == names.end()) {
        names.push_back(name);
    }
}

} // namespace

bool package_satisfies(const package::PackageInfo& info, const version::Constraint& constraint) {
    if (info.pkgname == constraint.name()) {
        return constraint.is_satisfied_by(info.version);
    }
    return std::ranges::any_of(info.provides, [&](const version::Constraint& provided) {
        return provided.name() == constraint.name() &&
               version_satisfies(constraint, provided.version());
    });
}

DependencyView::DependencyView(db::PackageStore& store, std::set<std::string, std::less<>> leaving,
                               std::span<const package::PackageInfo> arriving)
    : store_(store), leaving_(std::move(leaving)), arriving_(arriving) {}

core::Expected<std::vector<std::string>>
DependencyView::providers_before(const version::Constraint& constraint) {
    auto providers = store_.find_providers(constraint.name());
    if (!providers) {
        return std::unexpected(providers.error());
    }
    std::vector<std::string> names;
    for (const db::Provider& provider : *providers) {
        std::optional<version::Version> provided;
        if (provider.version) {
            auto parsed = version_from_text(*provider.version);
            if (!parsed) {
                return std::unexpected(parsed.error());
            }
            provided = std::move(*parsed);
        }
        if (version_satisfies(constraint, provided)) {
            add_once(names, provider.package_name);
        }
    }
    return names;
}

core::Expected<std::vector<std::string>>
DependencyView::providers_after(const version::Constraint& constraint) {
    auto before = providers_before(constraint);
    if (!before) {
        return before;
    }
    std::vector<std::string> names;
    for (const std::string& name : *before) {
        if (!is_leaving(name)) {
            names.push_back(name);
        }
    }
    for (const package::PackageInfo& info : arriving_) {
        if (package_satisfies(info, constraint)) {
            add_once(names, info.pkgname);
        }
    }
    return names;
}

bool DependencyView::is_leaving(std::string_view name) const {
    return leaving_.contains(name);
}

} // namespace kpb::transaction
