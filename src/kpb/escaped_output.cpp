// SPDX-License-Identifier: GPL-3.0-or-later
#include "escaped_output.hpp"

#include <algorithm>

#include "core/utf8.hpp"
#include "display_text.hpp"

namespace kpb::cli {

namespace {

/// A UTF-8 character has at most 4 bytes, so at most 3 can be cut off.
constexpr std::size_t longest_cut = 3;

/// Where a character cut short by the end of `text` starts, or text.size().
std::size_t start_of_cut_character(std::string_view text) {
    const std::size_t first = text.size() - std::min(text.size(), longest_cut);
    for (std::size_t start = first; start < text.size(); ++start) {
        if (core::is_truncated_sequence(text.substr(start))) {
            return start;
        }
    }
    return text.size();
}

} // namespace

EscapedOutput::EscapedOutput(std::ostream& stream) noexcept : stream_(&stream) {}

EscapedOutput::~EscapedOutput() {
    flush();
}

void EscapedOutput::write(std::string_view chunk) {
    std::string text = std::move(pending_);
    text += chunk;
    const std::size_t cut = start_of_cut_character(text);
    pending_ = text.substr(cut);
    text.resize(cut);
    *stream_ << escape_controls(text, LineBreaks::KeptWithReturns) << std::flush;
}

void EscapedOutput::flush() {
    if (!pending_.empty()) {
        *stream_ << escape_controls(pending_, LineBreaks::KeptWithReturns) << std::flush;
        pending_.clear();
    }
}

} // namespace kpb::cli
