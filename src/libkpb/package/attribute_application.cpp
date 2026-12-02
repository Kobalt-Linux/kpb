// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/attribute_application.hpp"

#include <map>
#include <string>
#include <string_view>

#include "core/account_name.hpp"
#include "fs/extended_attributes.hpp"
#include "package/capability_xattr.hpp"
#include "package/field_rules.hpp"

namespace kpb::package {

namespace {

constexpr std::uint32_t setuid_bit = 04000;
constexpr std::uint32_t setgid_bit = 02000;
constexpr std::uint32_t special_bits = 07000;
constexpr std::uint32_t max_mode = 07777;

using AttributesByPath = std::map<std::string, const PathAttributes*, std::less<>>;

std::unexpected<core::Error> invalid(std::string_view path, std::string_view key) {
    return std::unexpected(core::Error(core::ErrorCode::PackageInvalidAttributes,
                                       {std::string(path), std::string(key)}));
}

std::unexpected<core::Error> undeclared(std::string_view path, std::string_view what) {
    return std::unexpected(core::Error(core::ErrorCode::PackageUndeclaredPrivilege,
                                       {std::string(path), std::string(what)}));
}

/// Checks one attrs entry against the entry it applies to.
core::Expected<void> validate(const PathAttributes& attributes, const ManifestEntry& entry) {
    if (attributes.owner && !core::is_valid_account_name(*attributes.owner)) {
        return invalid(attributes.path, "owner");
    }
    if (attributes.group && !core::is_valid_account_name(*attributes.group)) {
        return invalid(attributes.path, "group");
    }
    if (attributes.mode && (*attributes.mode > max_mode || entry.type == EntryType::Symlink)) {
        return invalid(attributes.path, "mode");
    }
    if (attributes.caps) {
        if (entry.type != EntryType::File || !capability_xattr_from_text(*attributes.caps)) {
            return invalid(attributes.path, "caps");
        }
    }
    return {};
}

core::Expected<AttributesByPath> index_attributes(std::span<const PathAttributes> attributes,
                                                  const std::vector<ManifestEntry>& manifest) {
    std::map<std::string, const ManifestEntry*, std::less<>> entries;
    for (const ManifestEntry& entry : manifest) {
        entries.emplace(entry.path, &entry);
    }

    AttributesByPath indexed;
    for (const PathAttributes& item : attributes) {
        const auto entry = entries.find(item.path);
        if (entry == entries.end()) {
            return std::unexpected(
                core::Error(core::ErrorCode::PackageAttributesPathMissing, {item.path}));
        }
        if (!indexed.emplace(item.path, &item).second) {
            return invalid(item.path, "path"); // listed twice (D93)
        }
        if (auto valid = validate(item, *entry->second); !valid) {
            return std::unexpected(valid.error());
        }
    }
    return indexed;
}

/// D16 and D26: privileges on disk must be declared; other attributes are dropped.
core::Expected<void> check_disk_state(const std::filesystem::path& root, const ManifestEntry& entry,
                                      const PathAttributes* declared,
                                      std::vector<core::Warning>& warnings) {
    if (declared == nullptr || !declared->mode) {
        if ((entry.mode & setuid_bit) != 0) {
            return undeclared(entry.path, "setuid");
        }
        if ((entry.mode & setgid_bit) != 0) {
            return undeclared(entry.path, "setgid");
        }
    }

    const auto names = fs::list_extended_attributes(root / entry.path);
    if (!names) {
        return std::unexpected(names.error());
    }
    for (const std::string& name : *names) {
        if (name == capability_xattr_name) {
            if (declared == nullptr || !declared->caps) {
                return undeclared(entry.path, "caps");
            }
            continue; // the declared value is what goes into the package
        }
        warnings.emplace_back(core::WarningCode::ExtendedAttributeDiscarded,
                              std::vector<std::string>{entry.path, name});
    }
    return {};
}

void apply(ManifestEntry& entry, const PathAttributes* declared) {
    if (entry.type != EntryType::Symlink) {
        entry.mode &= ~special_bits;
    }
    if (declared == nullptr) {
        return;
    }
    if (declared->owner) {
        entry.owner = *declared->owner;
    }
    if (declared->group) {
        entry.group = *declared->group;
    }
    if (declared->mode) {
        entry.mode = *declared->mode;
    }
    entry.caps = declared->caps;
}

} // namespace

core::Expected<std::vector<core::Warning>>
apply_attributes(const std::filesystem::path& root, std::vector<ManifestEntry>& manifest,
                 std::span<const PathAttributes> attributes) {
    const auto indexed = index_attributes(attributes, manifest);
    if (!indexed) {
        return std::unexpected(indexed.error());
    }

    std::vector<core::Warning> warnings;
    for (ManifestEntry& entry : manifest) {
        const auto found = indexed->find(entry.path);
        const PathAttributes* declared = found == indexed->end() ? nullptr : found->second;
        if (auto checked = check_disk_state(root, entry, declared, warnings); !checked) {
            return std::unexpected(checked.error());
        }
        apply(entry, declared);
    }
    return warnings;
}

} // namespace kpb::package
