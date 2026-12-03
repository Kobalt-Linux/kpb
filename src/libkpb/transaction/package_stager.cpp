// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/package_stager.hpp"

#include <cerrno>
#include <string>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

#include "package/capability_xattr.hpp"

namespace kpb::transaction {

namespace {

constexpr std::string_view temporary_suffix = ".kpb-tmp";
constexpr std::string_view new_file_suffix = ".kpbnew";
constexpr mode_t permission_bits = 07777;

std::unexpected<core::Error> failure(core::ErrorCode code, const std::filesystem::path& path) {
    const int error_number = errno;
    return std::unexpected(core::Error(code, {path.string(), std::to_string(error_number)}));
}

std::filesystem::path with_suffix(const std::filesystem::path& path, std::string_view suffix) {
    std::filesystem::path result = path;
    result += suffix;
    return result;
}

/// A leftover from an interrupted run must not be reused.
void remove_stale(const std::filesystem::path& path) {
    ::unlink(path.c_str());
}

core::Expected<void> set_capabilities(int descriptor, const std::filesystem::path& path,
                                      const std::string& text) {
    auto value = package::capability_xattr_from_text(text);
    if (!value) {
        return std::unexpected(value.error());
    }
    const std::string name(package::capability_xattr_name);
    if (::fsetxattr(descriptor, name.c_str(), value->data(), value->size(), 0) != 0) {
        return failure(core::ErrorCode::FileAttributesFailed, path);
    }
    return {};
}

} // namespace

PackageStager::PackageStager(StagingContext context, StagedChanges& changes)
    : context_(std::move(context)), changes_(changes) {}

core::Expected<void> PackageStager::add_directory(const package::ManifestEntry& entry) {
    const auto owner = ownership_of(entry);
    if (!owner) {
        return std::unexpected(owner.error());
    }
    const std::filesystem::path path = context_.root / entry.path;

    struct stat status{};
    if (::lstat(path.c_str(), &status) == 0) {
        // Checked in step 4 to be a directory; shared as it is (D110).
        if ((status.st_mode & permission_bits) != entry.mode || status.st_uid != owner->uid ||
            status.st_gid != owner->gid) {
            warnings_.emplace_back(core::WarningCode::DirectoryAttributesDiffer,
                                   std::vector<std::string>{entry.path});
        }
        return {};
    }

    if (::mkdir(path.c_str(), S_IRWXU) != 0) {
        return failure(core::ErrorCode::DirectoryCreationFailed, path);
    }
    changes_.add_created_directory(path);
    // chown before chmod: chown clears the setuid and setgid bits.
    if (::lchown(path.c_str(), owner->uid, owner->gid) != 0 ||
        ::chmod(path.c_str(), entry.mode) != 0) {
        return failure(core::ErrorCode::FileAttributesFailed, path);
    }
    return {};
}

core::Expected<void> PackageStager::add_symlink(const package::ManifestEntry& entry) {
    const auto owner = ownership_of(entry);
    if (!owner) {
        return std::unexpected(owner.error());
    }
    const std::filesystem::path path = context_.root / entry.path;
    const std::filesystem::path temporary = with_suffix(path, temporary_suffix);
    remove_stale(temporary);
    changes_.add_staged_file(temporary, path);
    if (::symlink(entry.link_target.value_or("").c_str(), temporary.c_str()) != 0) {
        return failure(core::ErrorCode::FileWriteFailed, temporary);
    }
    if (::lchown(temporary.c_str(), owner->uid, owner->gid) != 0) {
        return failure(core::ErrorCode::FileAttributesFailed, temporary);
    }
    return {};
}

core::Expected<void> PackageStager::begin_file(const package::ManifestEntry& entry) {
    const BackupAction action = backup_action_for(entry.path);
    if (action == BackupAction::Keep) {
        return {}; // the data is read, and checked, but not written
    }
    std::filesystem::path final_path = context_.root / entry.path;
    if (action == BackupAction::WriteNew) {
        final_path = with_suffix(final_path, new_file_suffix);
        warnings_.emplace_back(core::WarningCode::BackupSavedAsNew,
                               std::vector<std::string>{entry.path});
    }
    current_temporary_ = with_suffix(final_path, temporary_suffix);
    remove_stale(current_temporary_);
    changes_.add_staged_file(current_temporary_, final_path);

    const int descriptor =
        ::open(current_temporary_.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC,
               S_IRUSR | S_IWUSR);
    if (descriptor < 0) {
        return failure(core::ErrorCode::FileOpenFailed, current_temporary_);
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
            return failure(core::ErrorCode::FileWriteFailed, current_temporary_);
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
    const auto owner = ownership_of(entry);
    if (!owner) {
        return std::unexpected(owner.error());
    }
    // Order matters: chown clears setuid, setgid and capabilities.
    if (::fchown(file.get(), owner->uid, owner->gid) != 0 ||
        ::fchmod(file.get(), entry.mode) != 0) {
        return failure(core::ErrorCode::FileAttributesFailed, current_temporary_);
    }
    if (entry.caps) {
        return set_capabilities(file.get(), current_temporary_, *entry.caps);
    }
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

BackupAction PackageStager::backup_action_for(const std::string& path) const {
    const auto found = context_.backup_actions.find(path);
    return found == context_.backup_actions.end() ? BackupAction::Install : found->second;
}

} // namespace kpb::transaction
