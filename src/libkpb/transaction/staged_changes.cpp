// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/staged_changes.hpp"

#include <cerrno>
#include <ranges>
#include <string>
#include <utility>

#include <fcntl.h>
#include <unistd.h>

namespace kpb::transaction {

namespace {

constexpr std::string_view temporary_suffix = ".kpb-tmp";

} // namespace

std::string temporary_name_of(const std::string& name) {
    return name + std::string(temporary_suffix);
}

StagedChanges::StagedChanges(const fs::RootDirectory& root) noexcept : root_(&root) {}

StagedChanges::~StagedChanges() {
    if (!settled_) {
        discard();
    }
}

StagedChanges::StagedChanges(StagedChanges&& other) noexcept
    : root_(other.root_), created_directories_(std::move(other.created_directories_)),
      staged_files_(std::move(other.staged_files_)), settled_(other.settled_) {
    other.settled_ = true;
}

void StagedChanges::add_created_directory(std::string directory) {
    created_directories_.push_back(std::move(directory));
}

void StagedChanges::add_staged_file(std::string final_path) {
    staged_files_.push_back(std::move(final_path));
}

core::Expected<void> StagedChanges::commit() {
    settled_ = true;
    for (std::size_t index = 0; index < staged_files_.size(); ++index) {
        const std::string& file = staged_files_[index];
        auto parent = root_->open_parent(file, fs::Resolution::NoSymlinks);
        const int descriptor = parent ? parent->directory.get() : -1;
        if (!parent || ::renameat(descriptor, temporary_name_of(parent->name).c_str(), descriptor,
                                  parent->name.c_str()) != 0) {
            const int error_number = parent ? errno : parent.error().value();
            delete_staged_files(index);
            return std::unexpected(
                core::Error(core::ErrorCode::FileRenameFailed,
                            {root_->shown(file).string(), std::to_string(error_number)}));
        }
    }
    return {};
}

void StagedChanges::discard() noexcept {
    settled_ = true;
    delete_staged_files(0);
    // Created in order from parent to child, so the reverse removes children first.
    for (const std::string& directory : std::views::reverse(created_directories_)) {
        if (auto parent = root_->open_parent(directory, fs::Resolution::NoSymlinks)) {
            ::unlinkat(parent->directory.get(), parent->name.c_str(), AT_REMOVEDIR);
        }
    }
}

void StagedChanges::delete_staged_files(std::size_t from) noexcept {
    for (std::size_t index = from; index < staged_files_.size(); ++index) {
        if (auto parent = root_->open_parent(staged_files_[index], fs::Resolution::NoSymlinks)) {
            ::unlinkat(parent->directory.get(), temporary_name_of(parent->name).c_str(), 0);
        }
    }
}

} // namespace kpb::transaction
