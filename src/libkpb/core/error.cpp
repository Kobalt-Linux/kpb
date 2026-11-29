// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/error.hpp"

#include <utility>

namespace kpb::core {

Error::Error(ErrorCode code, std::vector<std::string> params)
    : code_(code), params_(std::move(params)) {}

ErrorCode Error::code() const noexcept {
    return code_;
}

const std::vector<std::string>& Error::params() const noexcept {
    return params_;
}

} // namespace kpb::core
