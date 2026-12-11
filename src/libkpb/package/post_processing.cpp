// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/post_processing.hpp"

#include <utility>

#include "package/attribute_application.hpp"
#include "package/binary_stripping.hpp"
#include "package/build_directory_references.hpp"
#include "package/content_removal.hpp"
#include "package/hardlink_conversion.hpp"
#include "package/library_dependencies.hpp"
#include "package/package_checks.hpp"
#include "package/package_root_scanner.hpp"

namespace kpb::package {

namespace {

void append(std::vector<core::Warning>& target, std::vector<core::Warning>&& source) {
    target.insert(target.end(), std::make_move_iterator(source.begin()),
                  std::make_move_iterator(source.end()));
}

/// Step 1: everything that changes files in the package root.
core::Expected<std::vector<core::Warning>>
change_files_on_disk(const PostProcessingRequest& request) {
    const std::filesystem::path& root = request.package_root;
    if (!request.options.docs) {
        if (auto removed = remove_documentation(root); !removed) {
            return std::unexpected(removed.error());
        }
    }
    if (!request.options.staticlibs) {
        if (auto removed = remove_shadowed_static_libraries(root); !removed) {
            return std::unexpected(removed.error());
        }
    }
    // Hardlinks first: strip writes new files and would break them silently.
    auto warnings = convert_hardlinks(root);
    if (!warnings) {
        return warnings;
    }
    if (request.options.strip) {
        if (auto stripped = strip_binaries(root); !stripped) {
            return std::unexpected(stripped.error());
        }
    }
    return warnings;
}

} // namespace

core::Expected<PostProcessingResult> post_process(const PostProcessingRequest& request) {
    const std::filesystem::path& root = request.package_root;
    PostProcessingResult result;

    auto disk_warnings = change_files_on_disk(request);
    if (!disk_warnings) {
        return std::unexpected(disk_warnings.error());
    }
    append(result.warnings, std::move(*disk_warnings));

    auto manifest = scan_package_root(root);
    if (!manifest) {
        return std::unexpected(manifest.error());
    }
    result.manifest = std::move(*manifest);

    if (auto checked = check_forbidden_paths(result.manifest); !checked) {
        return std::unexpected(checked.error());
    }
    if (auto checked = check_backups(result.manifest, request.backups); !checked) {
        return std::unexpected(checked.error());
    }

    auto attribute_warnings = apply_attributes(root, result.manifest, request.attributes);
    if (!attribute_warnings) {
        return std::unexpected(attribute_warnings.error());
    }
    append(result.warnings, std::move(*attribute_warnings));
    // After the attributes, which set owners, modes and capabilities.
    if (auto checked = check_privileged_locations(result.manifest); !checked) {
        return std::unexpected(checked.error());
    }

    if (request.architecture_independent) {
        const auto elf = find_first_elf(root, result.manifest);
        if (!elf) {
            return std::unexpected(elf.error());
        }
        if (*elf) {
            return std::unexpected(
                core::Error(core::ErrorCode::PackageElfInArchitectureIndependent, {**elf}));
        }
    }
    if (request.options.autodeps) {
        auto libraries = collect_library_dependencies(root, result.manifest);
        if (!libraries) {
            return std::unexpected(libraries.error());
        }
        result.library_provides = std::move(libraries->provides);
        result.library_depends = std::move(libraries->depends);
        append(result.warnings, std::move(libraries->warnings));
    }

    auto references =
        find_build_directory_references(root, result.manifest, request.build_directory);
    if (!references) {
        return std::unexpected(references.error());
    }
    append(result.warnings, std::move(*references));
    return result;
}

} // namespace kpb::package
