// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/recipe_copy.hpp"

#include <array>
#include <cerrno>
#include <climits>
#include <memory>
#include <string>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "fs/file_descriptor.hpp"

namespace kpb::build {

namespace {

constexpr mode_t permission_bits = 0777;
/// The owner must still be able to enter and list every copied directory.
constexpr mode_t owner_directory_bits = 0700;

std::unexpected<core::Error> failure(core::ErrorCode code, const std::filesystem::path& path,
                                     int error_number) {
    return std::unexpected(core::Error(code, {path.string(), std::to_string(error_number)}));
}

std::unexpected<core::Error> write_failed(const std::filesystem::path& path) {
    return failure(core::ErrorCode::FileWriteFailed, path, errno);
}

std::unexpected<core::Error> read_failed(const std::filesystem::path& path) {
    return failure(core::ErrorCode::FileReadFailed, path, errno);
}

/// The names in a directory, read through a copy of its descriptor.
core::Expected<std::vector<std::string>> names_in(int directory,
                                                  const std::filesystem::path& shown) {
    const int copy = ::fcntl(directory, F_DUPFD_CLOEXEC, 0);
    if (copy < 0) {
        return read_failed(shown);
    }
    const std::unique_ptr<DIR, int (*)(DIR*)> stream(::fdopendir(copy), &::closedir);
    if (!stream) {
        ::close(copy);
        return read_failed(shown);
    }
    std::vector<std::string> names;
    errno = 0;
    while (const dirent* entry = ::readdir(stream.get())) {
        const std::string name = entry->d_name;
        if (name != "." && name != "..") {
            names.push_back(name);
        }
        errno = 0;
    }
    if (errno != 0) {
        return read_failed(shown);
    }
    return names;
}

/// Where a copy reads from and writes to: two descriptors, files or directories.
struct CopyEnds {
    int from;
    int to;
};

core::Expected<void> copy_bytes(CopyEnds files, const std::filesystem::path& shown) {
    std::array<char, 65536> buffer{};
    while (true) {
        const ssize_t count = ::read(files.from, buffer.data(), buffer.size());
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count < 0) {
            return read_failed(shown);
        }
        if (count == 0) {
            return {};
        }
        for (ssize_t done = 0; done < count;) {
            const ssize_t written =
                ::write(files.to, buffer.data() + done, static_cast<std::size_t>(count - done));
            if (written < 0 && errno != EINTR) {
                return write_failed(shown);
            }
            done += written < 0 ? 0 : written;
        }
    }
}

core::Expected<void> copy_symlink(CopyEnds directories, const std::string& name,
                                  const std::filesystem::path& shown) {
    std::array<char, PATH_MAX> target{};
    const ssize_t length =
        ::readlinkat(directories.from, name.c_str(), target.data(), target.size());
    if (length < 0 || static_cast<std::size_t>(length) == target.size()) {
        return read_failed(shown);
    }
    const std::string text(target.data(), static_cast<std::size_t>(length));
    if (::symlinkat(text.c_str(), directories.to, name.c_str()) != 0) {
        return write_failed(shown);
    }
    return {};
}

core::Expected<void> copy_directory(CopyEnds directories, const std::filesystem::path& shown);

/// Copies one entry. The type comes from fstat() on what was opened, with
/// O_NOFOLLOW, so swapping an entry for a symlink or a FIFO in the meantime
/// cannot make the copy follow it or block (D131, D194).
core::Expected<void> copy_entry(CopyEnds directories, const std::string& name,
                                const std::filesystem::path& shown) {
    const int from = directories.from;
    const int to = directories.to;
    struct stat link_status{};
    if (::fstatat(from, name.c_str(), &link_status, AT_SYMLINK_NOFOLLOW) != 0) {
        return read_failed(shown);
    }
    if (S_ISLNK(link_status.st_mode)) {
        return copy_symlink(directories, name, shown);
    }
    const fs::FileDescriptor source(
        ::openat(from, name.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_NOCTTY | O_CLOEXEC));
    if (!source.is_open()) {
        return read_failed(shown);
    }
    struct stat status{};
    if (::fstat(source.get(), &status) != 0) {
        return read_failed(shown);
    }
    const mode_t mode = status.st_mode & permission_bits;
    if (S_ISDIR(status.st_mode)) {
        if (::mkdirat(to, name.c_str(), mode | owner_directory_bits) != 0) {
            return write_failed(shown);
        }
        const fs::FileDescriptor copy(
            ::openat(to, name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
        if (!copy.is_open()) {
            return write_failed(shown);
        }
        return copy_directory({.from = source.get(), .to = copy.get()}, shown);
    }
    if (!S_ISREG(status.st_mode)) {
        return std::unexpected(
            core::Error(core::ErrorCode::BuildRecipeSpecialFile, {shown.string()}));
    }
    const fs::FileDescriptor copy(
        ::openat(to, name.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, mode));
    if (!copy.is_open()) {
        return write_failed(shown);
    }
    return copy_bytes({.from = source.get(), .to = copy.get()}, shown);
}

core::Expected<void> copy_directory(CopyEnds directories, const std::filesystem::path& shown) {
    auto names = names_in(directories.from, shown);
    if (!names) {
        return std::unexpected(names.error());
    }
    for (const std::string& name : *names) {
        if (auto copied = copy_entry(directories, name, shown / name); !copied) {
            return copied;
        }
    }
    return {};
}

} // namespace

core::Expected<void> copy_recipe(const std::filesystem::path& recipe_directory,
                                 const std::filesystem::path& destination) {
    const fs::FileDescriptor source(
        ::open(recipe_directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (!source.is_open()) {
        return read_failed(recipe_directory);
    }
    struct stat status{};
    if (::fstat(source.get(), &status) != 0) {
        return read_failed(recipe_directory);
    }
    if (::mkdir(destination.c_str(), (status.st_mode & permission_bits) | owner_directory_bits) !=
        0) {
        return write_failed(destination);
    }
    const fs::FileDescriptor copy(
        ::open(destination.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    if (!copy.is_open()) {
        return write_failed(destination);
    }
    return copy_directory({.from = source.get(), .to = copy.get()}, recipe_directory);
}

} // namespace kpb::build
