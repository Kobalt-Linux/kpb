// SPDX-License-Identifier: GPL-3.0-or-later
#include "recipe/source_list.hpp"

#include <array>
#include <optional>
#include <set>
#include <string_view>

#include "core/hex.hpp"
#include "package/field_rules.hpp"
#include "recipe/recipe_errors.hpp"
#include "recipe/recipe_file_name.hpp"

namespace kpb::recipe {

namespace {

constexpr std::string_view source_variable = "source";
constexpr std::string_view rename_separator = "::";
constexpr std::string_view scheme_separator = "://";
constexpr std::array<std::string_view, 3> url_schemes = {"https", "http", "ftp"}; // D125

/// Where a source comes from, before its hash is attached.
struct Location {
    std::string name;
    std::optional<std::string> url;
};

bool is_url(std::string_view text) noexcept {
    const auto separator = text.find(scheme_separator);
    if (separator == std::string_view::npos ||
        separator + scheme_separator.size() == text.size()) {
        return false;
    }
    const std::string_view scheme = text.substr(0, separator);
    for (const std::string_view known : url_schemes) {
        if (scheme == known) {
            return package::is_valid_single_line_text(text);
        }
    }
    return false;
}

/// The last component of the URL's path, without query or fragment.
std::string_view name_from_url(std::string_view url) noexcept {
    std::string_view path = url.substr(url.find(scheme_separator) + scheme_separator.size());
    path = path.substr(0, path.find_first_of("?#"));
    const auto slash = path.rfind('/');
    // Without a '/', the URL is only a host: there is no file name.
    return slash == std::string_view::npos ? std::string_view{} : path.substr(slash + 1);
}

/// The "::" that renames, if any. It must come before the URL's "://", so that
/// one inside the URL (an IPv6 address) is not taken for it.
std::optional<std::size_t> rename_position(std::string_view entry) noexcept {
    const auto rename = entry.find(rename_separator);
    if (rename == std::string_view::npos) {
        return std::nullopt;
    }
    const auto scheme = entry.find(scheme_separator);
    if (scheme != std::string_view::npos && scheme < rename) {
        return std::nullopt;
    }
    return rename;
}

core::Expected<Location> read_location(std::string_view entry,
                                       const std::filesystem::path& recipe_directory) {
    if (const auto rename = rename_position(entry)) {
        const std::string_view name = entry.substr(0, *rename);
        const std::string_view url = entry.substr(*rename + rename_separator.size());
        // Only downloads are renamed (D123).
        if (!is_plain_file_name(name) || !is_url(url)) {
            return invalid_value(source_variable, entry);
        }
        return Location{.name = std::string(name), .url = std::string(url)};
    }
    if (is_url(entry)) {
        const std::string_view name = name_from_url(entry);
        if (!is_plain_file_name(name)) {
            return invalid_value(source_variable, entry);
        }
        return Location{.name = std::string(name), .url = std::string(entry)};
    }
    if (!is_plain_file_name(entry)) {
        return invalid_value(source_variable, entry);
    }
    if (!is_recipe_file(recipe_directory, entry)) {
        return std::unexpected(core::Error(core::ErrorCode::RecipeMissingFile,
                                           {std::string(source_variable), std::string(entry)}));
    }
    return Location{.name = std::string(entry), .url = std::nullopt};
}

core::Expected<void> mark_not_extracted(std::vector<SourceEntry>& sources,
                                        std::span<const std::string> noextract) {
    for (const std::string& name : noextract) {
        bool found = false;
        for (SourceEntry& source : sources) {
            if (source.name == name) {
                source.extract = false;
                found = true;
            }
        }
        if (!found) {
            return invalid_value("noextract", name);
        }
    }
    return {};
}

} // namespace

core::Expected<std::vector<SourceEntry>>
read_sources(const SourceLists& lists, const std::filesystem::path& recipe_directory) {
    if (lists.sources.size() != lists.sha256sums.size()) {
        return std::unexpected(core::Error(core::ErrorCode::RecipeChecksumCount,
                                           {std::to_string(lists.sources.size()),
                                            std::to_string(lists.sha256sums.size())}));
    }

    std::vector<SourceEntry> sources;
    sources.reserve(lists.sources.size());
    std::set<std::string, std::less<>> names;
    for (std::size_t index = 0; index < lists.sources.size(); ++index) {
        auto location = read_location(lists.sources[index], recipe_directory);
        if (!location) {
            return std::unexpected(location.error());
        }
        const auto hash = core::sha256_from_hex(lists.sha256sums[index]);
        if (!hash) {
            return invalid_value("sha256sums", lists.sha256sums[index]);
        }
        if (!names.insert(location->name).second) {
            return duplicate_value(source_variable, location->name);
        }
        sources.push_back({.name = std::move(location->name),
                           .url = std::move(location->url),
                           .sha256 = *hash,
                           .extract = true});
    }

    if (auto marked = mark_not_extracted(sources, lists.noextract); !marked) {
        return std::unexpected(marked.error());
    }
    return sources;
}

} // namespace kpb::recipe
