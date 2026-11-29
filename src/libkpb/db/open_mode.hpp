// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::db {

/// How a database file is opened.
enum class OpenMode : std::uint8_t {
    ReadOnly,  ///< Never writes; fails if the file does not exist.
    ReadWrite, ///< Creates the file if needed.
};

} // namespace kpb::db
