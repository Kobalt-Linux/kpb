// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/atomic_write.hpp"

#include <cerrno>
#include <cstdio>
#include <string>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "fs/file_descriptor.hpp"

namespace kpb::fs {

namespace {

std::unexpected<core::Error> write_failed(const std::filesystem::path& file, int error_number) {
    return std::unexpected(core::Error(core::ErrorCode::FileWriteFailed,
                                       {file.string(), std::to_string(error_number)}));
}

core::Expected<void> write_all(int descriptor, std::string_view contents,
                               const std::filesystem::path& file) {
    while (!contents.empty()) {
        const ssize_t written = ::write(descriptor, contents.data(), contents.size());
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return write_failed(file, errno);
        }
        contents.remove_prefix(static_cast<std::size_t>(written));
    }
    return {};
}

/// Where the new contents are written before the rename.
std::filesystem::path temporary_path_for(const std::filesystem::path& file) {
    std::filesystem::path temporary = file;
    temporary += ".kpb-tmp";
    return temporary;
}

/// Gives the temporary file the mode and owner the final file must have.
core::Expected<void> copy_metadata(int descriptor, const std::filesystem::path& file,
                                   mode_t mode_for_new_file) {
    struct stat existing{};
    if (::stat(file.c_str(), &existing) != 0) {
        if (errno != ENOENT) {
            return write_failed(file, errno);
        }
        if (::fchmod(descriptor, mode_for_new_file) != 0) {
            return write_failed(file, errno);
        }
        return {};
    }
    // Owner first: changing it clears the setuid and setgid bits.
    if (::fchown(descriptor, existing.st_uid, existing.st_gid) != 0 ||
        ::fchmod(descriptor, existing.st_mode & 07777U) != 0) {
        return write_failed(file, errno);
    }
    return {};
}

core::Expected<void> flush_directory(const std::filesystem::path& directory) {
    const FileDescriptor descriptor(::open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (!descriptor.is_open() || ::fsync(descriptor.get()) != 0) {
        return write_failed(directory, errno);
    }
    return {};
}

/// Writes the temporary file of `file`, with its final metadata, and flushes it.
core::Expected<void> write_temporary(const std::filesystem::path& file, std::string_view contents,
                                     mode_t mode_for_new_file) {
    const std::filesystem::path temporary = temporary_path_for(file);
    const FileDescriptor descriptor(
        ::open(temporary.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600));
    if (!descriptor.is_open()) {
        return write_failed(temporary, errno);
    }
    if (auto written = write_all(descriptor.get(), contents, temporary); !written) {
        return written;
    }
    if (auto copied = copy_metadata(descriptor.get(), file, mode_for_new_file); !copied) {
        return copied;
    }
    if (::fsync(descriptor.get()) != 0) {
        return write_failed(temporary, errno);
    }
    return {};
}

} // namespace

core::Expected<void> write_file_atomically(const std::filesystem::path& file,
                                           std::string_view contents, mode_t mode_for_new_file) {
    const std::filesystem::path temporary = temporary_path_for(file);
    auto written = write_temporary(file, contents, mode_for_new_file);
    if (written && std::rename(temporary.c_str(), file.c_str()) != 0) {
        written = write_failed(file, errno);
    }
    if (!written) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return written;
    }
    return flush_directory(file.parent_path());
}

} // namespace kpb::fs
