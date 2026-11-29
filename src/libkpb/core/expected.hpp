// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <expected>

#include "core/error.hpp"

namespace kpb::core {

/// Return type of every fallible function that crosses a module boundary (D7, D61).
template <typename T>
using Expected = std::expected<T, Error>;

} // namespace kpb::core
