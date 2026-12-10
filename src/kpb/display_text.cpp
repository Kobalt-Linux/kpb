// SPDX-License-Identifier: GPL-3.0-or-later
#include "display_text.hpp"

#include <format>
#include <vector>

namespace kpb::cli {

namespace {

constexpr unsigned char delete_character = 0x7F;
/// In UTF-8, U+0080 to U+009F are 0xC2 followed by 0x80 to 0x9F.
constexpr unsigned char c1_lead = 0xC2;
constexpr unsigned char c1_first = 0x80;
constexpr unsigned char c1_last = 0x9F;

bool is_c0_or_delete(unsigned char byte, LineBreaks line_breaks) {
    if (line_breaks == LineBreaks::Kept && (byte == '\n' || byte == '\t')) {
        return false;
    }
    return byte < 0x20 || byte == delete_character;
}

void append_escaped(std::string& text, unsigned char byte) {
    text += std::format("\\x{:02x}", byte);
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
    for (std::size_t index = 0; index < text.size(); ++index) {
        const auto byte = static_cast<unsigned char>(text[index]);
        const bool is_c1 = byte == c1_lead && index + 1 < text.size() &&
                           static_cast<unsigned char>(text[index + 1]) >= c1_first &&
                           static_cast<unsigned char>(text[index + 1]) <= c1_last;
        if (is_c1) {
            append_escaped(result, byte);
            append_escaped(result, static_cast<unsigned char>(text[++index]));
        } else if (is_c0_or_delete(byte, line_breaks)) {
            append_escaped(result, byte);
        } else {
            result += text[index];
        }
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
