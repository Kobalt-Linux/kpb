// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>
#include <string_view>

#include "core/expected.hpp"

namespace kpb::build {

/// The <builddir> of one build (docs/arquitetura.md, 2.4; D33):
///
///     <BUILDDIR>/kpb-<label>.XXXXXX/
///     ├── recipe/     copy of the recipe directory (startdir)
///     ├── src/        $srcdir
///     ├── pkg/        $pkgdir
///     ├── home/       $HOME
///     └── build.log
///
/// It is never removed on its own: the caller decides whether to keep it.
class BuildDirectory {
public:
    /// Creates the directory with mkdtemp(3), mode 0700, and its subdirectories
    /// except recipe/, which the recipe copy creates. Fails with BuildDirectoryFailed.
    [[nodiscard]] static core::Expected<BuildDirectory> create(const std::filesystem::path& build_root,
                                                               std::string_view label);

    /// An existing <builddir>, for code that runs inside one.
    explicit BuildDirectory(std::filesystem::path path);

    [[nodiscard]] const std::filesystem::path& path() const noexcept;
    [[nodiscard]] std::filesystem::path recipe() const;
    [[nodiscard]] std::filesystem::path sources() const;
    [[nodiscard]] std::filesystem::path package_root() const;
    [[nodiscard]] std::filesystem::path home() const;
    [[nodiscard]] std::filesystem::path log_file() const;

    /// Removes the directory and everything inside it; errors are ignored.
    void remove() const noexcept;

private:
    std::filesystem::path path_;
};

} // namespace kpb::build
