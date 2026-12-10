// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>

namespace kpb::i18n {

/// The gettext domain of KPB's messages (D59).
inline constexpr std::string_view text_domain = "kpb";

/// Marks a source message for xgettext without translating it, for tables that
/// are translated later (xgettext keyword "marked").
[[nodiscard]] constexpr const char* marked(const char* source) noexcept {
    return source;
}

/// Takes the locale from the environment and binds the "kpb" domain to the
/// catalogs under `locale_directory` (<prefix>/share/locale). Called once by
/// the frontend; without it every message stays in English.
void initialize(const std::filesystem::path& locale_directory);

/// The translation of an English source message, or the message itself.
/// Also an xgettext keyword.
[[nodiscard]] std::string tr(const char* source);

/// The form of a message for `count`, with the plural rules of the user's
/// language (D198): ngettext(3). Also an xgettext keyword.
[[nodiscard]] std::string tr_plural(const char* singular, const char* plural, std::uint64_t count);

/// Fills the positional placeholders {0}, {1}... of `pattern` (D59). A broken
/// translation does not throw: the placeholders are listed after the pattern.
[[nodiscard]] std::string fill(std::string_view pattern, std::span<const std::string> params);

} // namespace kpb::i18n
