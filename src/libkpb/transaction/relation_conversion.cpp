// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/relation_conversion.hpp"

#include "version/constraint_operator.hpp"

namespace kpb::transaction {

namespace {

db::RelationRecord record_of(db::RelationKind kind, const version::Constraint& constraint) {
    db::RelationRecord record{.kind = kind,
                              .name = constraint.name(),
                              .op = std::nullopt,
                              .version = std::nullopt,
                              .note = std::nullopt};
    const auto op = constraint.op();
    const auto& required = constraint.version();
    if (op && required) {
        record.op = std::string(version::to_symbol(*op));
        record.version = required->to_string();
    }
    return record;
}

void append_all(std::vector<db::RelationRecord>& records, db::RelationKind kind,
                const std::vector<version::Constraint>& constraints) {
    for (const version::Constraint& constraint : constraints) {
        records.push_back(record_of(kind, constraint));
    }
}

std::vector<std::string> relation_names(const db::PackageRecord& package, db::RelationKind kind) {
    std::vector<std::string> names;
    for (const db::RelationRecord& relation : package.relations) {
        if (relation.kind == kind) {
            names.push_back(relation.name);
        }
    }
    return names;
}

} // namespace

core::Expected<version::Constraint> constraint_from_record(const db::RelationRecord& relation) {
    std::string text = relation.name;
    if (relation.op && relation.version) {
        text += *relation.op + *relation.version;
    }
    return version::Constraint::parse(text);
}

core::Expected<version::Version> version_from_text(const std::string& text) {
    return version::Version::parse(text, version::PkgrelPolicy::Optional);
}

std::string version_text_of(const db::PackageRecord& package) {
    std::string text;
    if (package.epoch != 0) {
        text = std::to_string(package.epoch) + ":";
    }
    return text + package.pkgver + "-" + std::to_string(package.pkgrel);
}

std::vector<db::RelationRecord> relations_of(const package::PackageInfo& info) {
    std::vector<db::RelationRecord> records;
    append_all(records, db::RelationKind::Depends, info.depends);
    for (const package::OptionalDependency& optional : info.optdepends) {
        records.push_back({.kind = db::RelationKind::Optdepends,
                           .name = optional.name,
                           .op = std::nullopt,
                           .version = std::nullopt,
                           .note = optional.reason});
    }
    append_all(records, db::RelationKind::Provides, info.provides);
    append_all(records, db::RelationKind::Conflicts, info.conflicts);
    append_all(records, db::RelationKind::Replaces, info.replaces);
    return records;
}

std::vector<std::string> names_of(const package::PackageInfo& info) {
    std::vector<std::string> names = {info.pkgname};
    for (const version::Constraint& provided : info.provides) {
        names.push_back(provided.name());
    }
    return names;
}

std::vector<std::string> names_of(const db::PackageRecord& package) {
    std::vector<std::string> names = {package.name};
    names.reserve(package.relations.size() + 1);
    for (std::string& provided : relation_names(package, db::RelationKind::Provides)) {
        names.push_back(std::move(provided));
    }
    return names;
}

std::vector<std::string> dependency_names_of(const package::PackageInfo& info) {
    std::vector<std::string> names;
    names.reserve(info.depends.size());
    for (const version::Constraint& dependency : info.depends) {
        names.push_back(dependency.name());
    }
    return names;
}

std::vector<std::string> dependency_names_of(const db::PackageRecord& package) {
    return relation_names(package, db::RelationKind::Depends);
}

} // namespace kpb::transaction
