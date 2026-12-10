// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

#include <sys/types.h>

#include "core/expected.hpp"
#include "fs/file_descriptor.hpp"

namespace kpb::fs {

/// How a path below the root is resolved.
enum class Resolution : std::uint8_t {
    /// Symlinks are followed as if the root were "/", as in a chroot: nothing
    /// outside the root is ever reached (D15, D181). For the KPB's own files.
    InRoot,
    /// A symlink anywhere on the way is an error (ELOOP). For the paths of a
    /// package, which never go through symlinks (D110, D181).
    NoSymlinks,
};

/// A file opened below the root, or the errno of the failure.
using Opened = std::expected<FileDescriptor, std::error_code>;

/// The directory that holds an entry, opened, and the entry's name in it, for
/// the *at() calls.
struct ParentDirectory {
    FileDescriptor directory;
    std::string name;
};

/// The root of an operation (`--root`, "/" by default), held open, so that every
/// path below it is resolved by the kernel from this directory with openat2(),
/// and never by its text again (D181).
class RootDirectory {
public:
    [[nodiscard]] static core::Expected<RootDirectory> open(const std::filesystem::path& root);

    /// The root as given, for messages.
    [[nodiscard]] const std::filesystem::path& path() const noexcept;
    /// root / relative, for messages.
    [[nodiscard]] std::filesystem::path shown(std::string_view relative) const;

    /// Opens `relative` (no leading "/"). `flags` are those of open(); O_CLOEXEC
    /// is always added. An empty path, or ".", opens the root itself.
    [[nodiscard]] Opened open_below(std::string_view relative, int flags, Resolution resolution,
                                    mode_t mode = 0) const;

    /// Opens the directory that holds `relative` (which must name an entry).
    [[nodiscard]] std::expected<ParentDirectory, std::error_code>
    open_parent(std::string_view relative, Resolution resolution) const;

    /// Opens the directory `relative`, first creating each missing level with
    /// `mode`. Something that exists but is not a directory is ENOTDIR.
    [[nodiscard]] Opened make_directories(std::string_view relative, mode_t mode,
                                          Resolution resolution) const;

private:
    RootDirectory(FileDescriptor descriptor, std::filesystem::path path) noexcept;

    FileDescriptor descriptor_;
    std::filesystem::path path_;
};

/// The whole contents of the file `relative`, reached inside the root (D181), or
/// nothing if there is no such file. Only for small text files.
[[nodiscard]] core::Expected<std::optional<std::string>> read_text_below(const RootDirectory& root,
                                                                         std::string_view relative);

/// A path that reaches `name` inside an open directory through /proc/self/fd,
/// for APIs that only take paths. The kernel resolves the directory by its
/// descriptor, never by its name; `name` itself is looked up normally.
[[nodiscard]] std::filesystem::path path_through(const FileDescriptor& directory,
                                                 std::string_view name);

} // namespace kpb::fs
