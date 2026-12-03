// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/dependency_check.hpp"

#include <algorithm>
#include <set>
#include <string>
#include <tuple>

#include "transaction/relation_conversion.hpp"

namespace kpb::transaction {

namespace {

core::Error problem(core::ErrorCode code, std::vector<std::string> params) {
    return core::Error(code, std::move(params));
}

/// Collects problems once each, in the order found.
class ProblemList {
public:
    void add(core::ErrorCode code, std::vector<std::string> params) {
        if (seen_.emplace(code, params).second) {
            problems_.push_back(problem(code, std::move(params)));
        }
    }

    std::vector<core::Error> take() { return std::move(problems_); }

private:
    std::set<std::tuple<core::ErrorCode, std::vector<std::string>>> seen_;
    std::vector<core::Error> problems_;
};

/// Conflicts that installed packages declare against an arriving package.
core::Expected<void> add_declared_against(DependencyView& view, db::PackageStore& store,
                                          const package::PackageInfo& arriving,
                                          ProblemList& problems) {
    for (const std::string& name : names_of(arriving)) {
        auto declared = store.find_conflicting(name);
        if (!declared) {
            return std::unexpected(declared.error());
        }
        for (const db::Dependent& holder : *declared) {
            if (holder.package_name == arriving.pkgname || view.is_leaving(holder.package_name)) {
                continue;
            }
            auto conflict = constraint_from_record(holder.dependency);
            if (!conflict) {
                return std::unexpected(conflict.error());
            }
            if (package_satisfies(arriving, *conflict)) {
                problems.add(core::ErrorCode::PackageConflict,
                             {holder.package_name, arriving.pkgname, conflict->to_string()});
            }
        }
    }
    return {};
}

/// Packages that stay and depend on `name`, and lose what satisfied them (D107).
core::Expected<void> add_broken_dependents(DependencyView& view, db::PackageStore& store,
                                           const std::string& name, ProblemList& problems) {
    auto dependents = store.find_dependents(name);
    if (!dependents) {
        return std::unexpected(dependents.error());
    }
    for (const db::Dependent& dependent : *dependents) {
        if (view.is_leaving(dependent.package_name)) {
            continue; // removed, or checked as a new package
        }
        auto dependency = constraint_from_record(dependent.dependency);
        if (!dependency) {
            return std::unexpected(dependency.error());
        }
        auto before = view.providers_before(*dependency);
        auto after = view.providers_after(*dependency);
        if (!before || !after) {
            return std::unexpected(!before ? before.error() : after.error());
        }
        if (!before->empty() && after->empty()) {
            problems.add(core::ErrorCode::BrokenDependency,
                         {dependent.package_name, dependency->to_string()});
        }
    }
    return {};
}

} // namespace

core::Expected<std::vector<core::Error>>
check_new_dependencies(DependencyView& view, std::span<const package::PackageInfo> arriving) {
    ProblemList problems;
    for (const package::PackageInfo& info : arriving) {
        for (const version::Constraint& dependency : info.depends) {
            auto providers = view.providers_after(dependency);
            if (!providers) {
                return std::unexpected(providers.error());
            }
            if (providers->empty()) {
                problems.add(core::ErrorCode::UnsatisfiedDependency,
                             {info.pkgname, dependency.to_string()});
            }
        }
    }
    return problems.take();
}

core::Expected<std::vector<core::Error>>
check_dependents(DependencyView& view, db::PackageStore& store,
                 std::span<const db::PackageRecord> leaving) {
    ProblemList problems;
    for (const db::PackageRecord& package : leaving) {
        for (const std::string& name : names_of(package)) {
            if (auto checked = add_broken_dependents(view, store, name, problems); !checked) {
                return std::unexpected(checked.error());
            }
        }
    }
    return problems.take();
}

core::Expected<std::vector<core::Error>>
check_conflicts(DependencyView& view, db::PackageStore& store,
                std::span<const package::PackageInfo> arriving) {
    ProblemList problems;
    for (const package::PackageInfo& info : arriving) {
        for (const version::Constraint& conflict : info.conflicts) {
            auto providers = view.providers_after(conflict);
            if (!providers) {
                return std::unexpected(providers.error());
            }
            for (const std::string& other : *providers) {
                if (other != info.pkgname) {
                    problems.add(core::ErrorCode::PackageConflict,
                                 {info.pkgname, other, conflict.to_string()});
                }
            }
        }
        if (auto added = add_declared_against(view, store, info, problems); !added) {
            return std::unexpected(added.error());
        }
    }
    return problems.take();
}

} // namespace kpb::transaction
