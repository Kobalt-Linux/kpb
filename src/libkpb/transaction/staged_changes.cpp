// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/staged_changes.hpp"

#include <cerrno>
#include <ranges>
#include <string>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#include "fs/file_descriptor.hpp"
#include "package/capability_xattr.hpp"

namespace kpb::transaction {

namespace {

constexpr std::string_view temporary_suffix = ".kpb-tmp";

/// "usr/bin" for "usr/bin/tool", and "" for an entry at the root.
std::string directory_of(const std::string& path) {
    const std::size_t slash = path.rfind('/');
    return slash == std::string::npos ? std::string{} : path.substr(0, slash);
}

std::unexpected<core::Error> path_changed(const std::string& directory) {
    return std::unexpected(core::Error(core::ErrorCode::PathChangedDuringTransaction, {directory}));
}

std::unexpected<core::Error> attributes_failed(const std::filesystem::path& shown) {
    return std::unexpected(core::Error(core::ErrorCode::FileAttributesFailed,
                                       {shown.string(), std::to_string(errno)}));
}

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
      staged_files_(std::move(other.staged_files_)), directories_(std::move(other.directories_)),
      changed_directory_(std::move(other.changed_directory_)),
      privileges_(std::move(other.privileges_)), settled_(other.settled_) {
    other.settled_ = true;
}

void StagedChanges::add_created_directory(std::string directory) {
    created_directories_.push_back(std::move(directory));
}

void StagedChanges::add_staged_file(std::string final_path, const fs::ParentDirectory& parent) {
    struct stat status{};
    const std::string directory = directory_of(final_path);
    if (::fstat(parent.directory.get(), &status) != 0) {
        changed_directory_ = changed_directory_.value_or(directory);
    } else {
        const DirectoryIdentity identity{.device = status.st_dev, .inode = status.st_ino};
        const auto [found, inserted] = directories_.try_emplace(directory, identity);
        if (!inserted && found->second != identity) {
            changed_directory_ = changed_directory_.value_or(directory);
        }
    }
    staged_files_.push_back(std::move(final_path));
}

void StagedChanges::defer_privileges(std::string final_path, DeferredPrivileges privileges) {
    privileges_.insert_or_assign(std::move(final_path), std::move(privileges));
}

core::Expected<void> StagedChanges::commit() {
    auto ready = check_directories().and_then([&] { return apply_privileges(); });
    if (!ready) {
        discard();
        return ready;
    }
    return rename_all();
}

core::Expected<void> StagedChanges::check_directories() const {
    if (changed_directory_) {
        return path_changed(*changed_directory_);
    }
    for (const auto& [directory, identity] : directories_) {
        auto opened = root_->open_below(directory, O_PATH | O_DIRECTORY | O_NOFOLLOW,
                                        fs::Resolution::NoSymlinks);
        struct stat status{};
        if (!opened || ::fstat(opened->get(), &status) != 0 ||
            DirectoryIdentity{.device = status.st_dev, .inode = status.st_ino} != identity) {
            return path_changed(directory);
        }
    }
    return {};
}

core::Expected<void> StagedChanges::apply_privileges() const {
    for (const auto& [file, privileges] : privileges_) {
        const std::filesystem::path shown = root_->shown(temporary_name_of(file));
        auto parent = root_->open_parent(file, fs::Resolution::NoSymlinks);
        if (!parent) {
            return path_changed(directory_of(file));
        }
        const fs::FileDescriptor staged(::openat(parent->directory.get(),
                                                 temporary_name_of(parent->name).c_str(),
                                                 O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
        struct stat status{};
        if (!staged.is_open() || ::fstat(staged.get(), &status) != 0 || !S_ISREG(status.st_mode) ||
            status.st_ino != privileges.inode) {
            return path_changed(file);
        }
        if (::fchmod(staged.get(), privileges.mode) != 0) {
            return attributes_failed(shown);
        }
        if (!privileges.capabilities.empty() &&
            ::fsetxattr(staged.get(), std::string(package::capability_xattr_name).c_str(),
                        privileges.capabilities.data(), privileges.capabilities.size(), 0) != 0) {
            return attributes_failed(shown);
        }
    }
    return {};
}

core::Expected<void> StagedChanges::rename_all() {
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
