// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/staged_changes.hpp"

#include <cerrno>
#include <ranges>
#include <string>
#include <string_view>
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

std::unexpected<core::Error> rename_failed(const std::filesystem::path& shown, int error_number) {
    return std::unexpected(core::Error(core::ErrorCode::FileRenameFailed,
                                       {shown.string(), std::to_string(error_number)}));
}

std::unexpected<core::Error> attributes_failed(const std::filesystem::path& shown) {
    return std::unexpected(core::Error(core::ErrorCode::FileAttributesFailed,
                                       {shown.string(), std::to_string(errno)}));
}

std::unexpected<core::Error> unsafe_location(const std::string& file, std::string_view level) {
    return std::unexpected(
        core::Error(core::ErrorCode::PackagePrivilegedFileUnsafe, {file, std::string(level)}));
}

bool is_same_file(const struct stat& one, const struct stat& other) noexcept {
    return one.st_dev == other.st_dev && one.st_ino == other.st_ino;
}

/// Climbs from `descriptor`, the directory `directory` below the root, through
/// ".." up to the root: each level must belong to whoever runs the KPB (root in
/// a real installation, who can never grant more than it has) and not be
/// writable by group or others, and the climb must end at the root (D206).
core::Expected<void> check_root_only_chain(int descriptor, std::string_view directory,
                                           const struct stat& root, const std::string& file) {
    constexpr mode_t written_by_others = S_IWGRP | S_IWOTH;
    const uid_t trusted = ::geteuid();
    fs::FileDescriptor current(::fcntl(descriptor, F_DUPFD_CLOEXEC, 0));
    for (std::string_view level = directory;;) {
        struct stat status{};
        if (!current.is_open() || ::fstat(current.get(), &status) != 0) {
            return unsafe_location(file, level);
        }
        if (level.empty()) {
            if (!is_same_file(status, root)) {
                return path_changed(std::string(directory));
            }
            return {};
        }
        if (status.st_uid != trusted || (status.st_mode & written_by_others) != 0) {
            return unsafe_location(file, level);
        }
        current =
            fs::FileDescriptor(::openat(current.get(), "..", O_PATH | O_DIRECTORY | O_CLOEXEC));
        const auto slash = level.rfind('/');
        level = slash == std::string_view::npos ? std::string_view() : level.substr(0, slash);
    }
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
      privileges_(std::move(other.privileges_)), before_rename_(std::move(other.before_rename_)),
      settled_(other.settled_) {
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

void StagedChanges::on_each_rename(std::function<void(const std::string&)> observer) {
    before_rename_ = std::move(observer);
}

core::Expected<void> StagedChanges::commit() {
    if (auto checked = check_directories(); !checked) {
        discard();
        return checked;
    }
    settled_ = true;
    for (std::size_t index = 0; index < staged_files_.size(); ++index) {
        if (auto renamed = rename_one(staged_files_[index]); !renamed) {
            // The ones still waiting carry no privileges yet (D200).
            delete_staged_files(index + 1);
            return renamed;
        }
    }
    return {};
}

bool StagedChanges::has_recorded_identity(int descriptor, const std::string& directory) const {
    const auto recorded = directories_.find(directory);
    struct stat status{};
    return recorded != directories_.end() && ::fstat(descriptor, &status) == 0 &&
           DirectoryIdentity{.device = status.st_dev, .inode = status.st_ino} == recorded->second;
}

bool StagedChanges::path_leads_to_recorded(const std::string& directory) const {
    auto opened =
        root_->open_below(directory, O_PATH | O_DIRECTORY | O_NOFOLLOW, fs::Resolution::NoSymlinks);
    return opened && has_recorded_identity(opened->get(), directory);
}

core::Expected<void> StagedChanges::check_directories() const {
    if (changed_directory_) {
        return path_changed(*changed_directory_);
    }
    for (const auto& entry : directories_) {
        if (!path_leads_to_recorded(entry.first)) {
            return path_changed(entry.first);
        }
    }
    return {};
}

core::Expected<void> StagedChanges::rename_one(const std::string& file) {
    const std::string directory = directory_of(file);
    auto parent = root_->open_parent(file, fs::Resolution::NoSymlinks);
    if (!parent) {
        return rename_failed(root_->shown(file), parent.error().value());
    }
    // Everything below goes through this one descriptor: wherever the directory
    // is moved meanwhile, the staged file is reached through it (D200).
    const int descriptor = parent->directory.get();
    const std::string temporary = temporary_name_of(parent->name);
    if (!has_recorded_identity(descriptor, directory)) {
        ::unlinkat(descriptor, temporary.c_str(), 0);
        return path_changed(directory);
    }

    fs::FileDescriptor staged;
    const auto privileges = privileges_.find(file);
    if (privileges != privileges_.end()) {
        auto granted = root_only_chain(descriptor, file).and_then([&] {
            return grant_privileges(descriptor, temporary, privileges->second);
        });
        if (!granted) {
            ::unlinkat(descriptor, temporary.c_str(), 0);
            return std::unexpected(granted.error());
        }
        staged = std::move(*granted);
    }

    if (before_rename_) {
        before_rename_(file);
    }
    if (::renameat(descriptor, temporary.c_str(), descriptor, parent->name.c_str()) != 0) {
        const int error_number = errno;
        revoke_privileges(staged);
        ::unlinkat(descriptor, temporary.c_str(), 0);
        return rename_failed(root_->shown(file), error_number);
    }
    // Moved between the check and the rename: the file is not where the
    // database will say, so it does not stay there.
    if (!path_leads_to_recorded(directory)) {
        revoke_privileges(staged);
        ::unlinkat(descriptor, parent->name.c_str(), 0);
        return path_changed(directory);
    }
    return {};
}

core::Expected<void> StagedChanges::root_only_chain(int directory, const std::string& file) const {
    auto root = root_->open_below("", O_PATH | O_DIRECTORY, fs::Resolution::NoSymlinks);
    struct stat root_status{};
    if (!root || ::fstat(root->get(), &root_status) != 0) {
        return unsafe_location(file, "");
    }
    return check_root_only_chain(directory, directory_of(file), root_status, file);
}

core::Expected<fs::FileDescriptor>
StagedChanges::grant_privileges(int directory, const std::string& temporary,
                                const DeferredPrivileges& privileges) const {
    const std::filesystem::path shown = root_->shown(temporary);
    fs::FileDescriptor staged(
        ::openat(directory, temporary.c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
    struct stat status{};
    if (!staged.is_open() || ::fstat(staged.get(), &status) != 0 || !S_ISREG(status.st_mode) ||
        status.st_ino != privileges.inode) {
        return attributes_failed(shown);
    }
    if (::fchmod(staged.get(), privileges.mode) != 0) {
        return attributes_failed(shown);
    }
    if (!privileges.capabilities.empty() &&
        ::fsetxattr(staged.get(), std::string(package::capability_xattr_name).c_str(),
                    privileges.capabilities.data(), privileges.capabilities.size(), 0) != 0) {
        const int error_number = errno;
        revoke_privileges(staged);
        errno = error_number;
        return attributes_failed(shown);
    }
    return staged;
}

void StagedChanges::revoke_privileges(const fs::FileDescriptor& staged) noexcept {
    if (!staged.is_open()) {
        return;
    }
    struct stat status{};
    if (::fstat(staged.get(), &status) == 0) {
        ::fchmod(staged.get(), status.st_mode & ~static_cast<mode_t>(S_ISUID | S_ISGID));
    }
    ::fremovexattr(staged.get(), std::string(package::capability_xattr_name).c_str());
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
