// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/hardlink_conversion.hpp"

#include <algorithm>
#include <cerrno>
#include <map>
#include <string>
#include <system_error>
#include <utility>

#include <sys/stat.h>

namespace kpb::package {

namespace {

using InodeKey = std::pair<dev_t, ino_t>;

std::unexpected<core::Error> failure(core::ErrorCode code, const std::filesystem::path& path,
                                     int error_number) {
    return std::unexpected(core::Error(code, {path.string(), std::to_string(error_number)}));
}

/// Regular files with more than one link, grouped by inode, each group sorted.
core::Expected<std::map<InodeKey, std::vector<std::string>>>
find_link_groups(const std::filesystem::path& root) {
    std::map<InodeKey, std::vector<std::string>> groups;
    std::error_code error;
    for (auto iterator = std::filesystem::recursive_directory_iterator(root, error);
         !error && iterator != std::filesystem::recursive_directory_iterator();
         iterator.increment(error)) {
        struct stat status{};
        if (::lstat(iterator->path().c_str(), &status) != 0) {
            return failure(core::ErrorCode::FileReadFailed, iterator->path(), errno);
        }
        if (S_ISREG(status.st_mode) && status.st_nlink > 1) {
            groups[{status.st_dev, status.st_ino}].push_back(
                iterator->path().lexically_relative(root).string());
        }
    }
    if (error) {
        return failure(core::ErrorCode::FileReadFailed, root, error.value());
    }
    for (auto& [key, paths] : groups) {
        std::ranges::sort(paths);
    }
    return groups;
}

core::Expected<void> replace_with_symlink(const std::filesystem::path& root,
                                          const std::string& link, const std::string& target) {
    const std::filesystem::path link_path = root / link;
    const std::filesystem::path relative_target =
        std::filesystem::path(target).lexically_relative(std::filesystem::path(link).parent_path());

    std::error_code error;
    std::filesystem::remove(link_path, error);
    if (!error) {
        std::filesystem::create_symlink(relative_target, link_path, error);
    }
    if (error) {
        return failure(core::ErrorCode::FileWriteFailed, link_path, error.value());
    }
    return {};
}

} // namespace

core::Expected<std::vector<core::Warning>> convert_hardlinks(const std::filesystem::path& root) {
    const auto groups = find_link_groups(root);
    if (!groups) {
        return std::unexpected(groups.error());
    }

    std::vector<core::Warning> warnings;
    for (const auto& [key, paths] : *groups) {
        // A single path here means the other links are outside the root.
        for (std::size_t index = 1; index < paths.size(); ++index) {
            if (auto replaced = replace_with_symlink(root, paths[index], paths.front());
                !replaced) {
                return std::unexpected(replaced.error());
            }
            warnings.emplace_back(core::WarningCode::HardlinkConverted,
                                  std::vector<std::string>{paths[index], paths.front()});
        }
    }
    return warnings;
}

} // namespace kpb::package
