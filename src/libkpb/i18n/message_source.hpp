// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <span>
#include <string>

namespace kpb::i18n {

/// The English source of a message and how to read its parameters.
struct MessageSource {
    const char* text;
    /// The parameter that holds an errno value, shown as its description.
    std::optional<std::size_t> errno_param = std::nullopt;
    /// All the parameters form one list, given to the message as {0}.
    bool list = false;
};

/// A message with plain text parameters.
[[nodiscard]] constexpr MessageSource plain(const char* text) noexcept {
    return {.text = text, .errno_param = std::nullopt, .list = false};
}

/// A message whose parameter `index` holds an errno value.
[[nodiscard]] constexpr MessageSource with_errno(const char* text, std::size_t index) noexcept {
    return {.text = text, .errno_param = index, .list = false};
}

/// A message that shows all its parameters as one list, in {0}.
[[nodiscard]] constexpr MessageSource listing(const char* text) noexcept {
    return {.text = text, .errno_param = std::nullopt, .list = true};
}

/// Translates `source` and fills it with `params` (D59).
[[nodiscard]] std::string render(const MessageSource& source, std::span<const std::string> params);

} // namespace kpb::i18n
