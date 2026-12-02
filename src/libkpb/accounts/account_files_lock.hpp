// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <chrono>
#include <filesystem>

#include "core/expected.hpp"
#include "fs/file_descriptor.hpp"

namespace kpb::accounts {

/// The lock shadow-utils take before touching passwd and its siblings: a write
/// lock (fcntl) on "<etc>/.pwd.lock", as lckpwdf(3) does (D53). KPB implements the
/// protocol itself so that it locks the target root rather than the host's /etc.
/// Move-only; released on destruction.
class AccountFilesLock {
public:
    /// How long lckpwdf(3) waits, and KPB with it (D98).
    static constexpr std::chrono::milliseconds default_timeout{15000};

    [[nodiscard]] static core::Expected<AccountFilesLock>
    acquire(const std::filesystem::path& etc_directory,
            std::chrono::milliseconds timeout = default_timeout);

private:
    explicit AccountFilesLock(fs::FileDescriptor descriptor) noexcept;

    fs::FileDescriptor descriptor_;
};

} // namespace kpb::accounts
