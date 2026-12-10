// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/clean_command.hpp"

#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "db/package_store.hpp"
#include "fetch/cache_cleaning.hpp"
#include "i18n/translation.hpp"
#include "install_paths.hpp"
#include "installed_database.hpp"
#include "package/package_file_name.hpp"
#include "package_display.hpp"
#include "settings_loader.hpp"
#include "terminal.hpp"

namespace kpb::cli {

namespace {

/// The package cache of root (D170): fixed, never PKGDEST.
constexpr std::string_view package_cache = "/var/cache/kpb/pkg";

/// "<name>-<pkgver>-<pkgrel>-<arch>.kpkg.tar.zst" of each installed package
/// in the --root database (D172).
core::Expected<std::set<std::string, std::less<>>>
installed_file_names(const std::filesystem::path& root) {
    std::set<std::string, std::less<>> names;
    auto database = open_installed_database(root);
    if (!database || !*database) {
        return database ? core::Expected<std::set<std::string, std::less<>>>(names)
                        : std::unexpected(database.error());
    }
    db::PackageStore store(**database);
    const auto installed = store.list();
    if (!installed) {
        return std::unexpected(installed.error());
    }
    for (const db::PackageSummary& summary : *installed) {
        // The epoch is not part of the file name (D51).
        names.insert(std::format("{}-{}-{}-{}{}", summary.name, summary.pkgver, summary.pkgrel,
                                 summary.arch, package::package_extension));
    }
    return names;
}

std::uint64_t total_bytes(const std::vector<fetch::CacheEntry>& entries) {
    std::uint64_t bytes = 0;
    for (const fetch::CacheEntry& entry : entries) {
        bytes += entry.bytes;
    }
    return bytes;
}

} // namespace

ExitStatus run_clean(const Invocation& invocation) {
    const Identity identity = current_identity();
    const auto settings = load_build_settings(
        {.system_directory = config_directory, .general_file = invocation.global.config}, identity);
    if (!settings) {
        print_error(settings.error());
        return exit_status_for(settings.error());
    }
    fetch::CacheCleanRequest request{
        .package_cache =
            identity.is_root ? std::optional<std::filesystem::path>(package_cache) : std::nullopt,
        .source_cache = settings->source_cache,
        .installed_packages = {},
        .all = invocation.has("--all")};
    if (!request.all) {
        auto installed = installed_file_names(invocation.global.root);
        if (!installed) {
            print_error(installed.error());
            return exit_status_for(installed.error());
        }
        request.installed_packages = std::move(*installed);
    }

    const std::vector<fetch::CacheEntry> entries = fetch::plan_cache_cleaning(request);
    if (entries.empty()) {
        print_message(i18n::tr("Nothing to clean."));
        return ExitStatus::Success;
    }
    print_message(i18n::fill(i18n::tr_plural("{0} cache entry will be removed, freeing {1}.",
                                             "{0} cache entries will be removed, freeing {1}.",
                                             entries.size()),
                             {{std::to_string(entries.size()), size_text(total_bytes(entries))}}));
    switch (confirm({.assume_yes = invocation.global.yes, .break_deps = false})) {
    case Confirmation::Accepted:
        break;
    case Confirmation::Declined:
        print_message(i18n::tr("Cancelled."));
        return ExitStatus::Failure;
    case Confirmation::NeedsYes:
        print_error(i18n::tr("no terminal to confirm on; use --yes"));
        return ExitStatus::Failure;
    }
    const auto warnings = fetch::remove_cache_entries(entries);
    print_warnings(warnings);
    return warnings.empty() ? ExitStatus::Success : ExitStatus::Failure;
}

} // namespace kpb::cli
