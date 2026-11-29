// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::db {

/// Type of an entry in the files table. Directories live in their own table.
enum class FileType : std::uint8_t {
    File,    ///< 'f'
    Symlink, ///< 'l'
};

} // namespace kpb::db
