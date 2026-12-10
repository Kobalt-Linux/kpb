// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string_view>

#include "core/expected.hpp"
#include "fs/file_descriptor.hpp"
#include "fs/root_directory.hpp"

namespace kpb::db {

/// A file of the database directory: the path SQLite opens, which reaches the
/// directory through its descriptor, and the path shown in messages.
struct DatabaseFile {
    std::filesystem::path access;
    std::filesystem::path shown;
};

/// <root>/var/lib/kpb, held open: every file of the database is reached through
/// this descriptor, never through the text of its path again (D181). Move-only.
class DatabaseDirectory {
public:
    /// Makes sure <root>/var/lib/kpb exists before the lock is taken (D78), and
    /// opens it. Every missing level is created with mode 0755, whatever the
    /// umask, so that a transaction can start on an empty root during bootstrap.
    /// Existing levels are left as they are; symlinks among them are followed
    /// inside the root only.
    ///
    /// The directory must belong to the effective user and not be writable by
    /// group or others (DatabaseDirectoryUnsafe): otherwise its files could be
    /// swapped under the transaction (D181).
    [[nodiscard]] static core::Expected<DatabaseDirectory> prepare(const fs::RootDirectory& root);

    /// Opens an existing <root>/var/lib/kpb, to read; DatabaseNotFound if missing.
    [[nodiscard]] static core::Expected<DatabaseDirectory>
    open_existing(const fs::RootDirectory& root);

    [[nodiscard]] DatabaseFile file(std::string_view name) const;
    [[nodiscard]] const fs::FileDescriptor& descriptor() const noexcept;

private:
    DatabaseDirectory(fs::FileDescriptor descriptor, std::filesystem::path shown) noexcept;

    fs::FileDescriptor descriptor_;
    std::filesystem::path shown_;
};

} // namespace kpb::db
