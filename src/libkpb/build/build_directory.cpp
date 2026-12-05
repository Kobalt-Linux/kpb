// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/build_directory.hpp"

#include <cerrno>
#include <cstdlib>
#include <string>
#include <system_error>
#include <utility>

namespace kpb::build {

namespace {

std::unexpected<core::Error> failed(const std::filesystem::path& path, int error_number) {
    return std::unexpected(core::Error(core::ErrorCode::BuildDirectoryFailed,
                                       {path.string(), std::to_string(error_number)}));
}

} // namespace

core::Expected<BuildDirectory> BuildDirectory::create(const std::filesystem::path& build_root,
                                                      std::string_view label) {
    std::string pattern = (build_root / ("kpb-" + std::string(label) + ".XXXXXX")).string();
    if (::mkdtemp(pattern.data()) == nullptr) {
        return failed(build_root, errno);
    }
    BuildDirectory directory{std::filesystem::path(pattern)};
    for (const auto& subdirectory :
         {directory.sources(), directory.package_root(), directory.home()}) {
        std::error_code error;
        std::filesystem::create_directory(subdirectory, error);
        if (error) {
            directory.remove();
            return failed(subdirectory, error.value());
        }
    }
    return directory;
}

BuildDirectory::BuildDirectory(std::filesystem::path path) : path_(std::move(path)) {}

const std::filesystem::path& BuildDirectory::path() const noexcept {
    return path_;
}

std::filesystem::path BuildDirectory::recipe() const {
    return path_ / "recipe";
}

std::filesystem::path BuildDirectory::sources() const {
    return path_ / "src";
}

std::filesystem::path BuildDirectory::package_root() const {
    return path_ / "pkg";
}

std::filesystem::path BuildDirectory::home() const {
    return path_ / "home";
}

std::filesystem::path BuildDirectory::log_file() const {
    return path_ / "build.log";
}

void BuildDirectory::remove() const noexcept {
    std::error_code error;
    std::filesystem::remove_all(path_, error);
}

} // namespace kpb::build
