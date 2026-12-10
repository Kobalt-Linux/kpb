// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/package_delivery.hpp"

#include <array>
#include <cerrno>
#include <cstdio>
#include <string>
#include <system_error>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "build/package_validation.hpp"
#include "fs/file_descriptor.hpp"
#include "package/package_file_name.hpp"

namespace kpb::build {

namespace {

constexpr std::string_view log_extension = ".log";
/// Packages and logs in PKGDEST are readable by everyone.
constexpr mode_t delivered_mode = 0644;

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

/// Opens a file the build left, as root, without letting the build user point
/// it elsewhere: no symlink is followed, and it must be a regular file with no
/// other name, so it cannot be a hard link to a file of someone else (D185).
core::Expected<fs::FileDescriptor> open_build_output(const std::filesystem::path& from) {
    fs::FileDescriptor source(::open(from.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    struct stat status{};
    if (!source.is_open() || ::fstat(source.get(), &status) != 0 || !S_ISREG(status.st_mode) ||
        status.st_nlink != 1) {
        return std::unexpected(core::Error(core::ErrorCode::BuildOutputUnsafe, {from.string()}));
    }
    return source;
}

core::Expected<void> copy_contents(int source, const fs::FileDescriptor& destination,
                                   const std::filesystem::path& to) {
    std::array<char, 65536> buffer{};
    while (true) {
        const ssize_t count = ::read(source, buffer.data(), buffer.size());
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            return write_failed(to, errno);
        }
        if (count == 0) {
            return {};
        }
        std::string_view data(buffer.data(), static_cast<std::size_t>(count));
        while (!data.empty()) {
            const ssize_t written = ::write(destination.get(), data.data(), data.size());
            if (written < 0 && errno == EINTR) {
                continue;
            }
            if (written < 0) {
                return write_failed(to, errno);
            }
            data.remove_prefix(static_cast<std::size_t>(written));
        }
    }
}

/// Copies to "<to>.part", validates the copy if asked, and renames it.
core::Expected<void> copy_whole(const Copy& copy) {
    const std::filesystem::path& to = copy.to;
    std::filesystem::path partial = to;
    partial += ".part";
    auto source = open_build_output(copy.from);
    if (!source) {
        return std::unexpected(source.error());
    }
    std::error_code error;
    auto copied = [&] -> core::Expected<void> {
        const fs::FileDescriptor destination(
            ::open(partial.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC,
                   delivered_mode));
        if (!destination.is_open() || ::fchmod(destination.get(), delivered_mode) != 0) {
            return write_failed(to, errno);
        }
        return copy_contents(source->get(), destination, to);
    }();
    if (copied && copy.validate) {
        if (auto valid = validate_built_package(partial); !valid) {
            copied = std::unexpected(valid.error());
        }
    }
    if (copied && std::rename(partial.c_str(), to.c_str()) != 0) {
        copied = write_failed(to, errno);
    }
    if (!copied) {
        std::filesystem::remove(partial, error);
    }
    return copied;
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
