// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/library_dependencies.hpp"

#include <set>
#include <string_view>

#include "package/elf_reader.hpp"
#include "version/name_rules.hpp"

namespace kpb::package {

namespace {

/// "so:<soname>", if the soname can be written that way (D69); otherwise the
/// build fails rather than losing the dependency silently (D95).
core::Expected<std::string> library_name(const std::string& path, const std::string& soname) {
    std::string name = std::string(version::shared_object_prefix) + soname;
    if (!version::is_valid_relation_name(name)) {
        return std::unexpected(core::Error(core::ErrorCode::PackageInvalidSoname, {path, soname}));
    }
    return name;
}

} // namespace

core::Expected<LibraryDependencies>
collect_library_dependencies(const std::filesystem::path& root,
                             std::span<const ManifestEntry> manifest) {
    std::set<std::string> provided;
    std::set<std::string> needed;
    LibraryDependencies result;

    for (const ManifestEntry& entry : manifest) {
        if (entry.type != EntryType::File) {
            continue;
        }
        const auto elf = read_elf_info(root / entry.path);
        if (!elf) {
            return std::unexpected(elf.error());
        }
        if (!*elf) {
            continue;
        }
        if ((*elf)->soname) {
            auto name = library_name(entry.path, *(*elf)->soname);
            if (!name) {
                return std::unexpected(name.error());
            }
            provided.insert(std::move(*name));
        }
        for (const std::string& soname : (*elf)->needed) {
            // A path is loaded as it is, never looked up by soname (D92).
            if (soname.find('/') != std::string::npos) {
                result.warnings.emplace_back(core::WarningCode::FixedPathLibrary,
                                             std::vector<std::string>{entry.path, soname});
                continue;
            }
            auto name = library_name(entry.path, soname);
            if (!name) {
                return std::unexpected(name.error());
            }
            needed.insert(std::move(*name));
        }
    }

    result.provides.assign(provided.begin(), provided.end());
    for (const std::string& name : needed) {
        if (!provided.contains(name)) {
            result.depends.push_back(name);
        }
    }
    return result;
}

core::Expected<std::optional<std::string>> find_first_elf(const std::filesystem::path& root,
                                                          std::span<const ManifestEntry> manifest) {
    for (const ManifestEntry& entry : manifest) {
        if (entry.type != EntryType::File) {
            continue;
        }
        const auto elf = read_elf_info(root / entry.path);
        if (!elf) {
            return std::unexpected(elf.error());
        }
        if (*elf) {
            return entry.path;
        }
    }
    return std::nullopt;
}

} // namespace kpb::package
