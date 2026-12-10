// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/atomic_write.hpp"

#include <cerrno>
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

/// Where the file goes: an open directory, the name in it, and the path shown.
struct Target {
    int directory;
    std::string name;
    std::filesystem::path shown;
};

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

/// Gives the temporary file the mode and owner the final file must have.
core::Expected<void> copy_metadata(int descriptor, const Target& target, mode_t mode_for_new_file) {
    struct stat existing{};
    const bool exists =
        ::fstatat(target.directory, target.name.c_str(), &existing, AT_SYMLINK_NOFOLLOW) == 0;
    if (!exists && errno != ENOENT) {
        return write_failed(target.shown, errno);
    }
    if (!exists || !S_ISREG(existing.st_mode)) {
        if (::fchmod(descriptor, mode_for_new_file) != 0) {
            return write_failed(target.shown, errno);
        }
        return {};
    }
    // Owner first: changing it clears the setuid and setgid bits.
    if (::fchown(descriptor, existing.st_uid, existing.st_gid) != 0 ||
        ::fchmod(descriptor, existing.st_mode & 07777U) != 0) {
        return write_failed(target.shown, errno);
    }
    return {};
}

/// Writes the temporary file, with its final metadata, and flushes it.
core::Expected<void> write_temporary(const Target& target, const std::string& temporary,
                                     std::string_view contents, mode_t mode_for_new_file) {
    // A leftover from an interrupted run is replaced, never written through.
    ::unlinkat(target.directory, temporary.c_str(), 0);
    const FileDescriptor descriptor(::openat(target.directory, temporary.c_str(),
                                             O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC,
                                             0600));
    if (!descriptor.is_open()) {
        return write_failed(target.shown, errno);
    }
    if (auto written = write_all(descriptor.get(), contents, target.shown); !written) {
        return written;
    }
    if (auto copied = copy_metadata(descriptor.get(), target, mode_for_new_file); !copied) {
        return copied;
    }
    if (::fsync(descriptor.get()) != 0) {
        return write_failed(target.shown, errno);
    }
    return {};
}

core::Expected<void> write_atomically(const Target& target, std::string_view contents,
                                      mode_t mode_for_new_file) {
    const std::string temporary = target.name + ".kpb-tmp";
    auto written = write_temporary(target, temporary, contents, mode_for_new_file);
    if (written && ::renameat(target.directory, temporary.c_str(), target.directory,
                              target.name.c_str()) != 0) {
        written = write_failed(target.shown, errno);
    }
    if (!written) {
        ::unlinkat(target.directory, temporary.c_str(), 0);
        return written;
    }
    if (::fsync(target.directory) != 0) {
        return write_failed(target.shown.parent_path(), errno);
    }
    return {};
}

} // namespace

core::Expected<void> write_file_atomically(const std::filesystem::path& file,
                                           std::string_view contents, mode_t mode_for_new_file) {
    const std::filesystem::path parent =
        file.has_parent_path() ? file.parent_path() : std::filesystem::path(".");
    const FileDescriptor directory(::open(parent.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (!directory.is_open()) {
        return write_failed(file, errno);
    }
    return write_atomically(
        {.directory = directory.get(), .name = file.filename().string(), .shown = file}, contents,
        mode_for_new_file);
}

core::Expected<void> write_file_atomically(const RootDirectory& root, std::string_view relative,
                                           std::string_view contents, mode_t mode_for_new_file) {
    auto parent = root.open_parent(relative, Resolution::InRoot);
    if (!parent) {
        return write_failed(root.shown(relative), parent.error().value());
    }
    return write_atomically(
        {.directory = parent->directory.get(), .name = parent->name, .shown = root.shown(relative)},
        contents, mode_for_new_file);
}

} // namespace kpb::fs
