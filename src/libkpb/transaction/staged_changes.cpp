// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/staged_changes.hpp"

#include <cerrno>
#include <cstdio>
#include <ranges>
#include <string>
#include <utility>

#include <unistd.h>

namespace kpb::transaction {

StagedChanges::~StagedChanges() {
    if (!settled_) {
        discard();
    }
}

StagedChanges::StagedChanges(StagedChanges&& other) noexcept
    : created_directories_(std::move(other.created_directories_)),
      staged_files_(std::move(other.staged_files_)), settled_(other.settled_) {
    other.settled_ = true;
}

void StagedChanges::add_created_directory(std::filesystem::path directory) {
    created_directories_.push_back(std::move(directory));
}

void StagedChanges::add_staged_file(std::filesystem::path temporary,
                                    std::filesystem::path final_path) {
    staged_files_.push_back(
        {.temporary = std::move(temporary), .final_path = std::move(final_path)});
}

core::Expected<void> StagedChanges::commit() {
    settled_ = true;
    for (std::size_t index = 0; index < staged_files_.size(); ++index) {
        const StagedFile& file = staged_files_[index];
        if (std::rename(file.temporary.c_str(), file.final_path.c_str()) != 0) {
            const int error_number = errno;
            delete_staged_files(index);
            return std::unexpected(
                core::Error(core::ErrorCode::FileRenameFailed,
                            {file.final_path.string(), std::to_string(error_number)}));
        }
    }
    return {};
}

void StagedChanges::discard() noexcept {
    settled_ = true;
    delete_staged_files(0);
    // Created in order from parent to child, so the reverse removes children first.
    for (const std::filesystem::path& directory : std::views::reverse(created_directories_)) {
        ::rmdir(directory.c_str());
    }
}

void StagedChanges::delete_staged_files(std::size_t from) noexcept {
    for (std::size_t index = from; index < staged_files_.size(); ++index) {
        ::unlink(staged_files_[index].temporary.c_str());
    }
}

} // namespace kpb::transaction
