// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/warning.hpp"

#include <utility>

namespace kpb::core {

Warning::Warning(WarningCode code, std::vector<std::string> params)
    : code_(code), params_(std::move(params)) {}

WarningCode Warning::code() const noexcept {
    return code_;
}

const std::vector<std::string>& Warning::params() const noexcept {
    return params_;
}

} // namespace kpb::core
