// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <ostream>
#include <string>
#include <string_view>

namespace kpb::cli {

/// Output of a build on its way to the terminal (D202): written as it comes,
/// with its controls escaped like any text from a recipe (D187). Line breaks,
/// tabs and carriage returns stay, so progress lines still work. A multi-byte
/// character cut between two chunks waits for the rest of it. The build log
/// keeps the output as it was.
class EscapedOutput {
public:
    explicit EscapedOutput(std::ostream& stream) noexcept;
    ~EscapedOutput();

    EscapedOutput(const EscapedOutput&) = delete;
    EscapedOutput& operator=(const EscapedOutput&) = delete;
    EscapedOutput(EscapedOutput&&) = delete;
    EscapedOutput& operator=(EscapedOutput&&) = delete;

    void write(std::string_view chunk);

    /// Writes what is waiting, escaped as it is: the end of the output came.
    void flush();

private:
    std::ostream* stream_;
    std::string pending_; ///< The start of a character cut by the end of a chunk.
};

} // namespace kpb::cli
