// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/extended_attributes.hpp"

#include <cerrno>

#include <sys/xattr.h>

namespace kpb::fs {

namespace {

std::unexpected<core::Error> read_failed(const std::filesystem::path& path, int error_number) {
    return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                       {path.string(), std::to_string(error_number)}));
}

/// Splits the "name\0name\0" buffer that llistxattr fills.
std::vector<std::string> split_names(const std::string& buffer) {
    std::vector<std::string> names;
    std::size_t start = 0;
    while (start < buffer.size()) {
        const std::size_t end = buffer.find('\0', start);
        names.push_back(buffer.substr(start, end - start));
        start = end + 1;
    }
    return names;
}

} // namespace

core::Expected<std::vector<std::string>>
list_extended_attributes(const std::filesystem::path& path) {
    // The list can grow between the two calls; retry until it fits.
    while (true) {
        const ssize_t needed = ::llistxattr(path.c_str(), nullptr, 0);
        if (needed < 0) {
            if (errno == ENOTSUP) {
                return std::vector<std::string>{};
            }
            return read_failed(path, errno);
        }
        if (needed == 0) {
            return std::vector<std::string>{};
        }

        std::string buffer(static_cast<std::size_t>(needed), '\0');
        const ssize_t filled = ::llistxattr(path.c_str(), buffer.data(), buffer.size());
        if (filled >= 0) {
            buffer.resize(static_cast<std::size_t>(filled));
            return split_names(buffer);
        }
        if (errno != ERANGE) {
            return read_failed(path, errno);
        }
    }
}

core::Expected<std::optional<std::vector<std::uint8_t>>>
read_extended_attribute(const std::filesystem::path& path, const std::string& name) {
    while (true) {
        const ssize_t needed = ::lgetxattr(path.c_str(), name.c_str(), nullptr, 0);
        if (needed < 0) {
            if (errno == ENODATA || errno == ENOTSUP) {
                return std::nullopt;
            }
            return read_failed(path, errno);
        }
        std::vector<std::uint8_t> value(static_cast<std::size_t>(needed));
        const ssize_t filled = ::lgetxattr(path.c_str(), name.c_str(), value.data(), value.size());
        if (filled >= 0) {
            value.resize(static_cast<std::size_t>(filled));
            return value;
        }
        if (errno != ERANGE) {
            return read_failed(path, errno);
        }
    }
}

} // namespace kpb::fs
