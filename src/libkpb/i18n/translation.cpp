// SPDX-License-Identifier: GPL-3.0-or-later
#include "i18n/translation.hpp"

#include <array>
#include <clocale>
#include <format>

#include <libintl.h>

namespace kpb::i18n {

namespace {

/// The most parameters any message uses, with room to spare.
constexpr std::size_t max_params = 8;

const char* domain() noexcept {
    return text_domain.data();
}

} // namespace

void initialize(const std::filesystem::path& locale_directory) {
    std::setlocale(LC_ALL, "");
    ::bindtextdomain(domain(), locale_directory.c_str());
    ::bind_textdomain_codeset(domain(), "UTF-8");
}

std::string tr(const char* source) {
    return ::dgettext(domain(), source);
}

std::string tr_plural(const char* singular, const char* plural, std::uint64_t count) {
    return ::dngettext(domain(), singular, plural, static_cast<unsigned long>(count));
}

std::string fill(std::string_view pattern, std::span<const std::string> params) {
    // Unused arguments are allowed by std::format, so a fixed, padded set
    // serves every message.
    std::array<std::string_view, max_params> values{};
    for (std::size_t index = 0; index < params.size() && index < max_params; ++index) {
        values.at(index) = params[index];
    }
    try {
        return std::vformat(pattern,
                            std::make_format_args(values[0], values[1], values[2], values[3],
                                                  values[4], values[5], values[6], values[7]));
    } catch (const std::format_error&) {
        std::string text(pattern);
        for (const std::string& param : params) {
            text += " [" + param + "]";
        }
        return text;
    }
}

} // namespace kpb::i18n
