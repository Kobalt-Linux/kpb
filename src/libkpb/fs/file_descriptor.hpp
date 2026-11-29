// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace kpb::fs {

/// Owns a POSIX file descriptor and closes it on destruction. Move-only.
class FileDescriptor {
public:
    FileDescriptor() noexcept = default;
    explicit FileDescriptor(int descriptor) noexcept;
    ~FileDescriptor();

    FileDescriptor(const FileDescriptor&) = delete;
    FileDescriptor& operator=(const FileDescriptor&) = delete;
    FileDescriptor(FileDescriptor&& other) noexcept;
    FileDescriptor& operator=(FileDescriptor&& other) noexcept;

    [[nodiscard]] int get() const noexcept;
    [[nodiscard]] bool is_open() const noexcept;

private:
    void close() noexcept;

    int descriptor_ = -1;
};

} // namespace kpb::fs
