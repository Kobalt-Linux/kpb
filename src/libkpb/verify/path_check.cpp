// SPDX-License-Identifier: GPL-3.0-or-later
#include "verify/path_check.hpp"

#include <array>
#include <cerrno>
#include <climits>
#include <format>
#include <optional>
#include <string>
#include <string_view>

#include <sys/stat.h>
#include <unistd.h>

#include "core/number_parsing.hpp"
#include "fs/extended_attributes.hpp"
#include "package/capability_xattr.hpp"
#include "transaction/disk_hash.hpp"

namespace kpb::verify {

namespace {

using core::WarningCode;

constexpr mode_t permission_bits = 07777;

/// Collects the findings of one path.
class PathFindings {
public:
    PathFindings(const PathContext& context, std::string path, std::vector<Finding>& findings)
        : context_(context), path_(std::move(path)), findings_(findings) {}

    [[nodiscard]] const std::string& path() const noexcept { return path_; }

    void add(FindingKind kind, WarningCode code, std::vector<std::string> params = {}) {
        params.insert(params.begin(), path_);
        findings_.push_back(
            {.package = context_.package, .kind = kind, .detail = core::Warning(code, params)});
    }

    void divergence(WarningCode code, std::vector<std::string> params = {}) {
        add(FindingKind::Divergence, code, std::move(params));
    }

    void unverified(int error_number) {
        add(FindingKind::Unverified, WarningCode::VerifyUnreadable,
            {std::to_string(error_number)});
    }

    [[nodiscard]] bool is_backup() const noexcept { return context_.is_backup; }

private:
    const PathContext& context_;
    std::string path_;
    std::vector<Finding>& findings_;
};

std::string_view type_name(mode_t mode) {
    if (S_ISREG(mode)) {
        return "file";
    }
    if (S_ISLNK(mode)) {
        return "symlink";
    }
    return S_ISDIR(mode) ? "directory" : "other";
}

std::string octal(std::uint32_t mode) {
    return std::format("{:04o}", mode);
}

/// The errno an fs error carries as its second parameter, or EIO.
int error_number_of(const core::Error& error) {
    const auto& params = error.params();
    const auto number = params.size() > 1 ? core::parse_decimal_uint64(params[1]) : std::nullopt;
    return number && *number <= INT_MAX ? static_cast<int>(*number) : EIO;
}

/// lstat of the path; nothing if it was reported as missing or unreadable.
std::optional<struct stat> status_of(const std::filesystem::path& full, PathFindings& findings) {
    struct stat status{};
    if (::lstat(full.c_str(), &status) == 0) {
        return status;
    }
    if (errno == ENOENT || errno == ENOTDIR) {
        findings.divergence(WarningCode::VerifyMissing);
    } else {
        findings.unverified(errno);
    }
    return std::nullopt;
}

/// The mode, owner and group the database recorded for a path.
struct RecordedAttributes {
    std::uint32_t mode = 0;
    std::uint32_t uid = 0;
    std::uint32_t gid = 0;
    bool compare_mode = true; ///< False for symlinks.
};

/// Mode, owner and group, common to files and directories.
void check_attributes(const struct stat& status, const RecordedAttributes& recorded,
                      PathFindings& findings) {
    const std::uint32_t mode = recorded.mode;
    const std::uint32_t uid = recorded.uid;
    const std::uint32_t gid = recorded.gid;
    const bool compare_mode = recorded.compare_mode;
    const auto found_mode = static_cast<std::uint32_t>(status.st_mode & permission_bits);
    if (compare_mode && found_mode != (mode & permission_bits)) {
        findings.divergence(WarningCode::VerifyModeDiffers, {octal(mode), octal(found_mode)});
    }
    if (status.st_uid != uid) {
        findings.divergence(WarningCode::VerifyOwnerDiffers,
                            {std::to_string(uid), std::to_string(status.st_uid)});
    }
    if (status.st_gid != gid) {
        findings.divergence(WarningCode::VerifyGroupDiffers,
                            {std::to_string(gid), std::to_string(status.st_gid)});
    }
}

/// Size, then content: a different size already means different content.
void check_contents(const std::filesystem::path& full, const struct stat& status,
                    const db::FileRecord& file, PathFindings& findings) {
    const auto size = static_cast<std::uint64_t>(status.st_size);
    if (size != file.size) {
        if (findings.is_backup()) {
            findings.add(FindingKind::Note, WarningCode::VerifyBackupModified);
        } else {
            findings.divergence(WarningCode::VerifySizeDiffers,
                                {std::to_string(file.size), std::to_string(size)});
        }
        return;
    }
    const auto hash = transaction::hash_of_regular_file(full);
    if (!hash) {
        findings.unverified(error_number_of(hash.error()));
        return;
    }
    if (*hash != file.sha256) {
        if (findings.is_backup()) {
            findings.add(FindingKind::Note, WarningCode::VerifyBackupModified);
        } else {
            findings.divergence(WarningCode::VerifyContentDiffers);
        }
    }
}

void check_capabilities(const std::filesystem::path& full, const db::FileRecord& file,
                        PathFindings& findings) {
    const auto found =
        fs::read_extended_attribute(full, std::string(package::capability_xattr_name));
    if (!found) {
        findings.unverified(error_number_of(found.error()));
        return;
    }
    std::optional<std::vector<std::uint8_t>> expected;
    if (file.caps) {
        expected = package::capability_xattr_from_text(*file.caps).value_or(
            std::vector<std::uint8_t>{});
    }
    const bool same = expected && *found ? package::same_capabilities(*expected, **found)
                                         : expected.has_value() == found->has_value();
    if (!same) {
        findings.divergence(WarningCode::VerifyCapabilitiesDiffer,
                            {file.caps.value_or("none")});
    }
}

void check_link(const std::filesystem::path& full, const db::FileRecord& file,
                PathFindings& findings) {
    std::error_code error;
    const std::filesystem::path target = std::filesystem::read_symlink(full, error);
    if (error) {
        findings.unverified(error.value());
        return;
    }
    if (target.string() != file.link_target.value_or("")) {
        findings.divergence(WarningCode::VerifyLinkTargetDiffers,
                            {file.link_target.value_or(""), target.string()});
    }
}

} // namespace

void check_file(const PathContext& context, const db::FileRecord& file,
                std::vector<Finding>& findings) {
    PathFindings path(context, "/" + file.path, findings);
    const std::filesystem::path full = context.root / file.path;
    const auto status = status_of(full, path);
    if (!status) {
        return;
    }
    const bool is_link = file.type == db::FileType::Symlink;
    if (is_link ? !S_ISLNK(status->st_mode) : !S_ISREG(status->st_mode)) {
        path.divergence(WarningCode::VerifyTypeDiffers,
                        {is_link ? "symlink" : "file", std::string(type_name(status->st_mode))});
        return;
    }
    // A symlink's own mode means nothing on Linux.
    check_attributes(*status,
                     {.mode = file.mode, .uid = file.uid, .gid = file.gid, .compare_mode = !is_link},
                     path);
    if (is_link) {
        check_link(full, file, path);
        return;
    }
    check_contents(full, *status, file, path);
    check_capabilities(full, file, path);
}

void check_directory(const PathContext& context, const db::DirectoryRecord& directory,
                     std::vector<Finding>& findings) {
    PathFindings path(context, "/" + directory.path, findings);
    const auto status = status_of(context.root / directory.path, path);
    if (!status) {
        return;
    }
    if (!S_ISDIR(status->st_mode)) {
        path.divergence(WarningCode::VerifyTypeDiffers,
                        {"directory", std::string(type_name(status->st_mode))});
        return;
    }
    check_attributes(
        *status,
        {.mode = directory.mode, .uid = directory.uid, .gid = directory.gid, .compare_mode = true},
        path);
}

} // namespace kpb::verify
