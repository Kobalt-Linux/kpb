// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/root_sync.hpp"

#include <cerrno>
#include <string>

#include <fcntl.h>
#include <unistd.h>

#include "fs/file_descriptor.hpp"

namespace kpb::transaction {

core::Expected<void> sync_root(const std::filesystem::path& root) {
    const fs::FileDescriptor directory(::open(root.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
    if (!directory.is_open() || ::syncfs(directory.get()) != 0) {
        const int error_number = errno;
        return std::unexpected(core::Error(core::ErrorCode::SyncFailed,
                                           {root.string(), std::to_string(error_number)}));
    }
    return {};
}

} // namespace kpb::transaction
