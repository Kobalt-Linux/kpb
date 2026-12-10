// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/tree_removal.hpp"

#include <cerrno>
#include <memory>
#include <string>
#include <vector>

#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

#include "fs/file_descriptor.hpp"

namespace kpb::fs {

namespace {

std::error_code last_error() {
    return {errno, std::generic_category()};
}

/// The names in a directory, read through a copy of its descriptor.
std::error_code read_names(int directory, std::vector<std::string>& names) {
    const int copy = ::fcntl(directory, F_DUPFD_CLOEXEC, 0);
    if (copy < 0) {
        return last_error();
    }
    const std::unique_ptr<DIR, int (*)(DIR*)> stream(::fdopendir(copy), &::closedir);
    if (!stream) {
        const std::error_code error = last_error();
        ::close(copy);
        return error;
    }
    errno = 0;
    while (const dirent* entry = ::readdir(stream.get())) {
        const std::string name = entry->d_name;
        if (name != "." && name != "..") {
            names.push_back(name);
        }
        errno = 0;
    }
    return errno != 0 ? last_error() : std::error_code{};
}

std::error_code remove_entry(int parent, const std::string& name);

std::error_code empty_directory(int directory) {
    std::vector<std::string> names;
    if (const std::error_code error = read_names(directory, names)) {
        return error;
    }
    for (const std::string& name : names) {
        if (const std::error_code error = remove_entry(directory, name)) {
            return error;
        }
    }
    return {};
}

std::error_code remove_entry(int parent, const std::string& name) {
    if (::unlinkat(parent, name.c_str(), 0) == 0 || errno == ENOENT) {
        return {};
    }
    if (errno != EISDIR) {
        return last_error();
    }
    // A directory: opened without following, so a symlink put in its place
    // fails here with ELOOP or ENOTDIR instead of being entered.
    const FileDescriptor directory(
        ::openat(parent, name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    if (!directory.is_open()) {
        return last_error();
    }
    if (const std::error_code error = empty_directory(directory.get())) {
        return error;
    }
    if (::unlinkat(parent, name.c_str(), AT_REMOVEDIR) != 0 && errno != ENOENT) {
        return last_error();
    }
    return {};
}

} // namespace

std::error_code remove_tree(const std::filesystem::path& path) {
    const std::filesystem::path parent_path =
        path.has_parent_path() ? path.parent_path() : std::filesystem::path(".");
    const FileDescriptor parent(::open(parent_path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (!parent.is_open()) {
        return errno == ENOENT ? std::error_code{} : last_error();
    }
    return remove_entry(parent.get(), path.filename().string());
}

} // namespace kpb::fs
