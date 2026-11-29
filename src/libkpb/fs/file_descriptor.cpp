// SPDX-License-Identifier: GPL-3.0-or-later
#include "fs/file_descriptor.hpp"

#include <utility>

#include <unistd.h>

namespace kpb::fs {

FileDescriptor::FileDescriptor(int descriptor) noexcept : descriptor_(descriptor) {}

FileDescriptor::~FileDescriptor() {
    close();
}

FileDescriptor::FileDescriptor(FileDescriptor&& other) noexcept
    : descriptor_(std::exchange(other.descriptor_, -1)) {}

FileDescriptor& FileDescriptor::operator=(FileDescriptor&& other) noexcept {
    if (this != &other) {
        close();
        descriptor_ = std::exchange(other.descriptor_, -1);
    }
    return *this;
}

int FileDescriptor::get() const noexcept {
    return descriptor_;
}

bool FileDescriptor::is_open() const noexcept {
    return descriptor_ >= 0;
}

void FileDescriptor::close() noexcept {
    if (is_open()) {
        ::close(descriptor_);
        descriptor_ = -1;
    }
}

} // namespace kpb::fs
