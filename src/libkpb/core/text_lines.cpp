// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/text_lines.hpp"

namespace kpb::core {

std::vector<std::string_view> split_lines(std::string_view text) {
    if (text.ends_with('\n')) {
        text.remove_suffix(1);
    }

    std::vector<std::string_view> lines;
    if (text.empty()) {
        return lines;
    }

    std::size_t start = 0;
    while (true) {
        const std::size_t end = text.find('\n', start);
        if (end == std::string_view::npos) {
            lines.push_back(text.substr(start));
            return lines;
        }
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
}

} // namespace kpb::core
