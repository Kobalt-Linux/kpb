// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "db/package_record.hpp"
#include "package/package_info.hpp"

namespace kpb::cli {

/// One "Label : value" line of `kpb info` and `kpb query <name>` (D159). A
/// value with several lines is shown with the later lines under the first.
struct Field {
    std::string label; ///< Translated.
    std::string value;
};

/// "[epoch:]pkgver-pkgrel".
[[nodiscard]] std::string version_text(std::int64_t epoch, std::string_view pkgver,
                                       std::int64_t pkgrel);

/// A Unix time as local ISO 8601: "2026-12-09T14:03:22-03:00".
[[nodiscard]] std::string time_text(std::int64_t unix_time);

/// A size in bytes for people: "512 B", "3.4 KiB", "1.2 MiB".
[[nodiscard]] std::string size_text(std::uint64_t bytes);

/// The fields of a package file (`kpb info`).
[[nodiscard]] std::vector<Field> package_fields(const package::PackageInfo& info);

/// The fields of an installed package, with its reason and install date
/// (`kpb query <name>`).
[[nodiscard]] std::vector<Field> package_fields(const db::PackageRecord& record);

/// Prints the fields on standard output, with the labels aligned.
void print_fields(std::span<const Field> fields);

} // namespace kpb::cli
