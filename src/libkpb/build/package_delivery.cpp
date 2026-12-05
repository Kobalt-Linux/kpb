// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/package_delivery.hpp"

#include <cerrno>
#include <cstdio>
#include <string>
#include <system_error>

#include "build/package_validation.hpp"
#include "package/package_file_name.hpp"

namespace kpb::build {

namespace {

constexpr std::string_view log_extension = ".log";

std::unexpected<core::Error> write_failed(const std::filesystem::path& path, int error_number) {
    return std::unexpected(core::Error(core::ErrorCode::FileWriteFailed,
                                       {path.string(), std::to_string(error_number)}));
}

/// One file to copy whole.
struct Copy {
    const std::filesystem::path& from;
    const std::filesystem::path& to;
    bool validate; ///< Validate the copy as a package before renaming it.
};

/// Copies to "<to>.part", validates the copy if asked, and renames it.
core::Expected<void> copy_whole(const Copy& copy) {
    const std::filesystem::path& from = copy.from;
    const std::filesystem::path& to = copy.to;
    std::filesystem::path partial = to;
    partial += ".part";
    std::error_code error;
    std::filesystem::copy_file(from, partial, std::filesystem::copy_options::overwrite_existing,
                               error);
    if (error) {
        std::filesystem::remove(partial, error);
        return write_failed(to, error.value());
    }
    if (copy.validate) {
        if (auto valid = validate_built_package(partial); !valid) {
            std::filesystem::remove(partial, error);
            return std::unexpected(valid.error());
        }
    }
    if (std::rename(partial.c_str(), to.c_str()) != 0) {
        const int rename_error = errno;
        std::filesystem::remove(partial, error);
        return write_failed(to, rename_error);
    }
    return {};
}

std::string log_name_for(const std::filesystem::path& package) {
    std::string name = package.filename().string();
    if (name.ends_with(package::package_extension)) {
        name.resize(name.size() - package::package_extension.size());
    }
    return name + std::string(log_extension);
}

} // namespace

core::Expected<DeliveredFiles> deliver_package(const Delivery& delivery) {
    const std::filesystem::path& destination = delivery.destination;
    std::error_code error;
    std::filesystem::create_directories(destination, error);
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::DirectoryCreationFailed,
                                           {destination.string(), std::to_string(error.value())}));
    }
    DeliveredFiles delivered{.package = destination / delivery.package.filename(),
                             .log = destination / log_name_for(delivery.package)};
    if (auto copied =
            copy_whole({.from = delivery.package, .to = delivered.package, .validate = true});
        !copied) {
        return std::unexpected(copied.error());
    }
    if (auto copied = copy_whole({.from = delivery.log, .to = delivered.log, .validate = false});
        !copied) {
        return std::unexpected(copied.error());
    }
    return delivered;
}

} // namespace kpb::build
