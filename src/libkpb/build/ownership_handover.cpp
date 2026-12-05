// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/ownership_handover.hpp"

#include <cerrno>
#include <string>
#include <system_error>

#include <unistd.h>

namespace kpb::build {

namespace {

core::Expected<void> change_owner(const std::filesystem::path& path,
                                  const process::UserIds& user) {
    if (::lchown(path.c_str(), user.uid, user.gid) != 0) {
        return std::unexpected(core::Error(core::ErrorCode::FileAttributesFailed,
                                           {path.string(), std::to_string(errno)}));
    }
    return {};
}

} // namespace

core::Expected<void> hand_over(const std::filesystem::path& tree, const process::UserIds& user) {
    if (auto changed = change_owner(tree, user); !changed) {
        return changed;
    }
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator entry(tree, error), end;
         !error && entry != end; entry.increment(error)) {
        if (auto changed = change_owner(entry->path(), user); !changed) {
            return changed;
        }
    }
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                           {tree.string(), std::to_string(error.value())}));
    }
    return {};
}

core::Expected<void> prepare_source_cache(const std::filesystem::path& cache,
                                          const process::UserIds& user) {
    std::error_code error;
    if (std::filesystem::exists(cache, error)) {
        return {};
    }
    std::filesystem::create_directories(cache, error);
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::DirectoryCreationFailed,
                                           {cache.string(), std::to_string(error.value())}));
    }
    return change_owner(cache, user);
}

} // namespace kpb::build
