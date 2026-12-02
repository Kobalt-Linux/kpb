// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/content_removal.hpp"

#include <array>
#include <string>
#include <system_error>
#include <vector>

namespace kpb::package {

namespace {

std::unexpected<core::Error> write_failed(const std::filesystem::path& path,
                                          const std::error_code& error) {
    return std::unexpected(core::Error(core::ErrorCode::FileWriteFailed,
                                       {path.string(), std::to_string(error.value())}));
}

bool exists_without_following(const std::filesystem::path& path) {
    std::error_code error;
    return std::filesystem::exists(std::filesystem::symlink_status(path, error));
}

} // namespace

core::Expected<void> remove_documentation(const std::filesystem::path& root) {
    const std::array<std::filesystem::path, 2> directories = {root / "usr" / "share" / "doc",
                                                              root / "usr" / "share" / "info"};
    for (const auto& directory : directories) {
        std::error_code error;
        std::filesystem::remove_all(directory, error);
        if (error) {
            return write_failed(directory, error);
        }
    }
    return {};
}

core::Expected<void> remove_shadowed_static_libraries(const std::filesystem::path& root) {
    std::vector<std::filesystem::path> shadowed;
    std::error_code error;
    for (auto iterator = std::filesystem::recursive_directory_iterator(root, error);
         !error && iterator != std::filesystem::recursive_directory_iterator();
         iterator.increment(error)) {
        const std::filesystem::path& path = iterator->path();
        if (path.extension() != ".a" || !iterator->is_regular_file(error) ||
            iterator->is_symlink()) {
            continue;
        }
        std::filesystem::path shared = path;
        shared.replace_extension(".so");
        if (exists_without_following(shared)) {
            shadowed.push_back(path);
        }
    }
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                           {root.string(), std::to_string(error.value())}));
    }

    for (const auto& path : shadowed) {
        std::filesystem::remove(path, error);
        if (error) {
            return write_failed(path, error);
        }
    }
    return {};
}

} // namespace kpb::package
