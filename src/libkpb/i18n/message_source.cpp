// SPDX-License-Identifier: GPL-3.0-or-later
#include "i18n/message_source.hpp"

#include <charconv>
#include <cstring>
#include <vector>

#include "i18n/translation.hpp"

namespace kpb::i18n {

namespace {

/// strerror(3) of a decimal errno, already in the user's language, or the text
/// itself if it is not a number.
std::string describe_errno(const std::string& text) {
    int number = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{} || end != text.data() + text.size()) {
        return text;
    }
    return std::strerror(number); // NOLINT(concurrency-mt-unsafe): the CLI is single-threaded.
}

} // namespace

std::string render(const MessageSource& source, std::span<const std::string> params) {
    std::vector<std::string> values(params.begin(), params.end());
    if (source.list) {
        std::string joined;
        for (const std::string& value : params) {
            joined += (joined.empty() ? "" : ", ") + value;
        }
        values = {joined};
    }
    if (source.errno_param && *source.errno_param < values.size()) {
        values.at(*source.errno_param) = describe_errno(values.at(*source.errno_param));
    }
    return fill(tr(source.text), values);
}

} // namespace kpb::i18n
