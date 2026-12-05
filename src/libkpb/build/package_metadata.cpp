// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/package_metadata.hpp"

#include <algorithm>
#include <span>

namespace kpb::build {

namespace {

/// Adds the generated so: entries that are not declared already.
core::Expected<std::vector<version::Constraint>>
with_libraries(std::vector<version::Constraint> declared, std::span<const std::string> libraries) {
    for (const std::string& library : libraries) {
        const bool present = std::ranges::any_of(
            declared, [&](const version::Constraint& entry) { return entry.name() == library; });
        if (present) {
            continue;
        }
        auto constraint = version::Constraint::parse(library);
        if (!constraint) {
            return std::unexpected(constraint.error());
        }
        declared.push_back(std::move(*constraint));
    }
    return declared;
}

std::uint64_t installed_size(std::span<const package::ManifestEntry> manifest) {
    std::uint64_t size = 0;
    for (const package::ManifestEntry& entry : manifest) {
        size += entry.size;
    }
    return size;
}

} // namespace

core::Expected<package::PackageInfo> package_info_for(const MetadataInputs& inputs) {
    const recipe::Recipe& recipe = inputs.recipe;
    auto depends = with_libraries(recipe.depends, inputs.processed.library_depends);
    if (!depends) {
        return std::unexpected(depends.error());
    }
    auto provides = with_libraries(recipe.provides, inputs.processed.library_provides);
    if (!provides) {
        return std::unexpected(provides.error());
    }
    return package::PackageInfo{.pkgname = recipe.pkgname,
                                .version = recipe.version,
                                .pkgdesc = recipe.pkgdesc,
                                .url = recipe.url,
                                .arch = recipe.arch,
                                .builddate = inputs.builddate,
                                .packager = inputs.packager,
                                .size = installed_size(inputs.processed.manifest),
                                .licenses = recipe.licenses,
                                .depends = std::move(*depends),
                                .optdepends = recipe.optdepends,
                                .provides = std::move(*provides),
                                .conflicts = recipe.conflicts,
                                .replaces = recipe.replaces,
                                .backups = recipe.backups};
}

} // namespace kpb::build
