// SPDX-License-Identifier: GPL-3.0-or-later
#include "display_text.hpp"

#include <algorithm>
#include <format>
#include <vector>

#include "core/utf8.hpp"

namespace kpb::cli {

namespace {

constexpr unsigned char delete_character = 0x7F;
/// In UTF-8, U+0080 to U+009F are 0xC2 followed by 0x80 to 0x9F.
constexpr unsigned char c1_lead = 0xC2;
constexpr unsigned char c1_last = 0x9F;

bool is_kept(unsigned char byte, LineBreaks line_breaks) {
    switch (line_breaks) {
    case LineBreaks::Escaped:
        return false;
    case LineBreaks::Kept:
        return byte == '\n' || byte == '\t';
    case LineBreaks::KeptWithReturns:
        return byte == '\n' || byte == '\t' || byte == '\r';
    }
    return false;
}

bool is_c0_or_delete(unsigned char byte, LineBreaks line_breaks) {
    return (byte < 0x20 || byte == delete_character) && !is_kept(byte, line_breaks);
}

bool is_c1(std::string_view sequence) {
    return sequence.size() == 2 && static_cast<unsigned char>(sequence[0]) == c1_lead &&
           static_cast<unsigned char>(sequence[1]) <= c1_last;
}

void append_escaped(std::string& text, unsigned char byte) {
    text += std::format("\\x{:02x}", byte);
}

void append_all_escaped(std::string& text, std::string_view bytes) {
    for (const char byte : bytes) {
        append_escaped(text, static_cast<unsigned char>(byte));
    }
}

std::vector<std::string> escaped(const std::vector<std::string>& params) {
    std::vector<std::string> result;
    result.reserve(params.size());
    for (const std::string& param : params) {
        result.push_back(escape_controls(param, LineBreaks::Escaped));
    }
    return result;
}

} // namespace

std::string escape_controls(std::string_view text, LineBreaks line_breaks) {
    std::string result;
    result.reserve(text.size());
    while (!text.empty()) {
        // A byte that is not part of well-formed UTF-8 is escaped too: a lone
        // 0x9B is a C1 control for a terminal in an 8-bit locale (D202).
        const std::size_t length = std::max<std::size_t>(core::leading_sequence_length(text), 1);
        const std::string_view sequence = text.substr(0, length);
        const auto byte = static_cast<unsigned char>(sequence[0]);
        if (core::leading_sequence_length(text) == 0 || is_c1(sequence) ||
            (length == 1 && is_c0_or_delete(byte, line_breaks))) {
            append_all_escaped(result, sequence);
        } else {
            result += sequence;
        }
        text.remove_prefix(length);
    }
    return result;
}

core::Error displayable(const core::Error& error) {
    return core::Error(error.code(), escaped(error.params()));
}

core::Warning displayable(const core::Warning& warning) {
    return core::Warning(warning.code(), escaped(warning.params()));
}

} // namespace kpb::cli
