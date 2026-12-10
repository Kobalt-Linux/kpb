// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/file_reader.hpp"

#include <cerrno>
#include <string>
#include <utility>

#include <fcntl.h>
#include <unistd.h>

namespace kpb::fs {

namespace {

std::unexpected<core::Error> failure(core::ErrorCode code, const std::filesystem::path& file,
                                     int error_number) {
    return std::unexpected(core::Error(code, {file.string(), std::to_string(error_number)}));
}

} // namespace

FileReader::FileReader(std::filesystem::path file, FileDescriptor descriptor) noexcept
    : file_(std::move(file)), descriptor_(std::move(descriptor)) {}

core::Expected<FileReader> FileReader::open(const std::filesystem::path& file) {
    FileDescriptor descriptor(::open(file.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC));
    if (!descriptor.is_open()) {
        return failure(core::ErrorCode::FileOpenFailed, file, errno);
    }
    return FileReader(file, std::move(descriptor));
}

FileReader FileReader::adopt(std::filesystem::path file, FileDescriptor descriptor) {
    return {std::move(file), std::move(descriptor)};
}

core::Expected<std::size_t> FileReader::read(std::span<std::uint8_t> buffer) {
    std::size_t filled = 0;
    while (filled < buffer.size()) {
        const ssize_t result =
            ::read(descriptor_.get(), buffer.data() + filled, buffer.size() - filled);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            return failure(core::ErrorCode::FileReadFailed, file_, errno);
        }
        if (result == 0) {
            break;
        }
        filled += static_cast<std::size_t>(result);
    }
    return filled;
}

} // namespace kpb::fs
