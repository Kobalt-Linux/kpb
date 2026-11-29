// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

#include "core/error_code.hpp"

namespace kpb::core {

/// An error returned across module boundaries.
///
/// It holds a code and the values needed to build a message (for example the
/// offending text), but never a ready-made message, so the library stays
/// independent of the user's language.
class Error {
public:
    explicit Error(ErrorCode code, std::vector<std::string> params = {});

    [[nodiscard]] ErrorCode code() const noexcept;
    [[nodiscard]] const std::vector<std::string>& params() const noexcept;

private:
    ErrorCode code_;
    std::vector<std::string> params_;
};

} // namespace kpb::core
