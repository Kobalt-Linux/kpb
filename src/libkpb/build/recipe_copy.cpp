// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/recipe_copy.hpp"

#include <string>
#include <system_error>

namespace kpb::build {

namespace {

bool is_copied_type(std::filesystem::file_type type) noexcept {
    return type == std::filesystem::file_type::regular ||
           type == std::filesystem::file_type::directory ||
           type == std::filesystem::file_type::symlink;
}

std::unexpected<core::Error> copy_failed(const std::filesystem::path& path,
                                         const std::error_code& error) {
    return std::unexpected(core::Error(core::ErrorCode::FileWriteFailed,
                                       {path.string(), std::to_string(error.value())}));
}

core::Expected<void> refuse_special_files(const std::filesystem::path& recipe_directory) {
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator entry(recipe_directory, error), end;
         !error && entry != end; entry.increment(error)) {
        if (!is_copied_type(entry->symlink_status(error).type())) {
            return std::unexpected(
                core::Error(core::ErrorCode::BuildRecipeSpecialFile, {entry->path().string()}));
        }
    }
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                           {recipe_directory.string(),
                                            std::to_string(error.value())}));
    }
    return {};
}

} // namespace

core::Expected<void> copy_recipe(const std::filesystem::path& recipe_directory,
                                 const std::filesystem::path& destination) {
    if (auto checked = refuse_special_files(recipe_directory); !checked) {
        return checked;
    }
    std::error_code error;
    std::filesystem::copy(recipe_directory, destination,
                          std::filesystem::copy_options::recursive |
                              std::filesystem::copy_options::copy_symlinks,
                          error);
    if (error) {
        return copy_failed(destination, error);
    }
    return {};
}

} // namespace kpb::build
