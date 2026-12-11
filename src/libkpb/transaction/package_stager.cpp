// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/package_stager.hpp"

#include <cerrno>
#include <string>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include "package/capability_xattr.hpp"

namespace kpb::transaction {

namespace {

constexpr std::string_view new_file_suffix = ".kpbnew";
constexpr mode_t permission_bits = 07777;

std::unexpected<core::Error> failure(core::ErrorCode code, const std::filesystem::path& path,
                                     int error_number = errno) {
    return std::unexpected(core::Error(code, {path.string(), std::to_string(error_number)}));
}

} // namespace

PackageStager::PackageStager(StagingContext context, StagedChanges& changes)
    : context_(std::move(context)), changes_(changes) {}

core::Expected<void> PackageStager::add_directory(const package::ManifestEntry& entry) {
    const auto owner = ownership_of(entry);
    if (!owner) {
        return std::unexpected(owner.error());
    }
    auto parent = parent_of(entry.path);
    if (!parent) {
        return std::unexpected(parent.error());
    }
    const int directory = parent->directory.get();
    const std::filesystem::path shown = context_.root.shown(entry.path);

    struct stat status{};
    if (::fstatat(directory, parent->name.c_str(), &status, AT_SYMLINK_NOFOLLOW) == 0) {
        // Checked in step 4, and again now: it may have changed since (D110).
        if (!S_ISDIR(status.st_mode)) {
            return std::unexpected(
                core::Error(core::ErrorCode::FileTypeMismatch, {entry.path, context_.package}));
        }
        if ((status.st_mode & permission_bits) != entry.mode || status.st_uid != owner->uid ||
            status.st_gid != owner->gid) {
            warnings_.emplace_back(core::WarningCode::DirectoryAttributesDiffer,
                                   std::vector<std::string>{entry.path});
        }
        return {};
    }

    if (::mkdirat(directory, parent->name.c_str(), S_IRWXU) != 0) {
        return failure(core::ErrorCode::DirectoryCreationFailed, shown);
    }
    changes_.add_created_directory(entry.path);
    const fs::FileDescriptor created(
        ::openat(directory, parent->name.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    // chown before chmod: chown clears the setuid and setgid bits.
    if (!created.is_open() || ::fchown(created.get(), owner->uid, owner->gid) != 0 ||
        ::fchmod(created.get(), entry.mode) != 0) {
        return failure(core::ErrorCode::FileAttributesFailed, shown);
    }
    return {};
}

core::Expected<void> PackageStager::add_symlink(const package::ManifestEntry& entry) {
    const auto owner = ownership_of(entry);
    if (!owner) {
        return std::unexpected(owner.error());
    }
    auto parent = parent_of(entry.path);
    if (!parent) {
        return std::unexpected(parent.error());
    }
    const int directory = parent->directory.get();
    const std::string temporary = temporary_name_of(parent->name);
    const std::filesystem::path shown = context_.root.shown(temporary_name_of(entry.path));
    // A leftover from an interrupted run must not be reused.
    ::unlinkat(directory, temporary.c_str(), 0);
    changes_.add_staged_file(entry.path, *parent);
    if (::symlinkat(entry.link_target.value_or("").c_str(), directory, temporary.c_str()) != 0) {
        return failure(core::ErrorCode::FileWriteFailed, shown);
    }
    if (::fchownat(directory, temporary.c_str(), owner->uid, owner->gid, AT_SYMLINK_NOFOLLOW) !=
        0) {
        return failure(core::ErrorCode::FileAttributesFailed, shown);
    }
    return {};
}

core::Expected<void> PackageStager::begin_file(const package::ManifestEntry& entry) {
    const BackupAction action = backup_action_for(entry.path);
    if (action == BackupAction::Keep) {
        return {}; // the data is read, and checked, but not written
    }
    std::string final_path = entry.path;
    if (action == BackupAction::WriteNew) {
        final_path += new_file_suffix;
        warnings_.emplace_back(core::WarningCode::BackupSavedAsNew,
                               std::vector<std::string>{entry.path});
    }
    auto parent = parent_of(final_path);
    if (!parent) {
        return std::unexpected(parent.error());
    }
    const std::string temporary = temporary_name_of(parent->name);
    current_temporary_ = temporary_name_of(final_path);
    ::unlinkat(parent->directory.get(), temporary.c_str(), 0);
    changes_.add_staged_file(final_path, *parent);
    current_final_ = final_path;

    const int descriptor =
        ::openat(parent->directory.get(), temporary.c_str(),
                 O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, S_IRUSR | S_IWUSR);
    if (descriptor < 0) {
        return failure(core::ErrorCode::FileOpenFailed, context_.root.shown(current_temporary_));
    }
    current_file_ = fs::FileDescriptor(descriptor);
    return {};
}

core::Expected<void> PackageStager::write_file_data(std::span<const std::uint8_t> data) {
    if (!current_file_.is_open()) {
        return {};
    }
    while (!data.empty()) {
        const ssize_t written = ::write(current_file_.get(), data.data(), data.size());
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return failure(core::ErrorCode::FileWriteFailed,
                           context_.root.shown(current_temporary_));
        }
        data = data.subspan(static_cast<std::size_t>(written));
    }
    return {};
}

core::Expected<void> PackageStager::end_file(const package::ManifestEntry& entry) {
    if (!current_file_.is_open()) {
        return {};
    }
    const fs::FileDescriptor file = std::move(current_file_);
    const std::filesystem::path shown = context_.root.shown(current_temporary_);
    const auto owner = ownership_of(entry);
    if (!owner) {
        return std::unexpected(owner.error());
    }
    // Setuid, setgid and capabilities wait for the second phase, so a staged
    // file that is never renamed does not carry them (D200).
    const mode_t privilege_bits = S_ISUID | S_ISGID;
    if (::fchown(file.get(), owner->uid, owner->gid) != 0 ||
        ::fchmod(file.get(), entry.mode & ~privilege_bits) != 0) {
        return failure(core::ErrorCode::FileAttributesFailed, shown);
    }
    if ((entry.mode & privilege_bits) == 0 && !entry.caps) {
        return {};
    }
    DeferredPrivileges privileges{.mode = entry.mode, .capabilities = {}, .inode = 0};
    if (entry.caps) {
        auto value = package::capability_xattr_from_text(*entry.caps);
        if (!value) {
            return std::unexpected(value.error());
        }
        privileges.capabilities.assign(value->begin(), value->end());
    }
    struct stat status{};
    if (::fstat(file.get(), &status) != 0) {
        return failure(core::ErrorCode::FileAttributesFailed, shown);
    }
    privileges.inode = status.st_ino;
    changes_.defer_privileges(current_final_, std::move(privileges));
    return {};
}

std::vector<core::Warning> PackageStager::take_warnings() {
    return std::move(warnings_);
}

core::Expected<PackageStager::Ownership>
PackageStager::ownership_of(const package::ManifestEntry& entry) const {
    const auto uid = context_.accounts.uid_of(entry.owner);
    const auto gid = context_.accounts.gid_of(entry.group);
    if (!uid) {
        return std::unexpected(
            core::Error(core::ErrorCode::UnknownUser, {context_.package, entry.owner}));
    }
    if (!gid) {
        return std::unexpected(
            core::Error(core::ErrorCode::UnknownGroup, {context_.package, entry.group}));
    }
    return Ownership{.uid = *uid, .gid = *gid};
}

core::Expected<fs::ParentDirectory> PackageStager::parent_of(const std::string& path) const {
    auto parent = context_.root.open_parent(path, fs::Resolution::NoSymlinks);
    if (!parent) {
        if (parent.error().value() == ELOOP) {
            return std::unexpected(core::Error(core::ErrorCode::SymlinkOnPath, {path}));
        }
        return failure(core::ErrorCode::FileOpenFailed, context_.root.shown(path),
                       parent.error().value());
    }
    return std::move(*parent);
}

BackupAction PackageStager::backup_action_for(const std::string& path) const {
    const auto found = context_.backup_actions.find(path);
    return found == context_.backup_actions.end() ? BackupAction::Install : found->second;
}

} // namespace kpb::transaction
