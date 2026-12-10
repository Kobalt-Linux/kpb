// SPDX-License-Identifier: GPL-3.0-or-later
#include "i18n/warning_messages.hpp"

#include "i18n/translation.hpp"

namespace kpb::i18n {

namespace {

constexpr std::size_t second = 1;

} // namespace

MessageSource warning_message(core::WarningCode code) noexcept {
    using enum core::WarningCode;
    switch (code) {
    case HardlinkConverted:
        return plain(marked("hard link /{0} was stored as a symbolic link to /{1}"));
    case ExtendedAttributeDiscarded:
        return plain(marked("extended attribute {1} of /{0} was discarded"));
    case BuildDirectoryReference:
        return plain(marked("/{0} contains the path of the build directory"));
    case FixedPathLibrary:
        return plain(marked("/{0} needs {1} by path; it is not a so: dependency"));
    case UnprovidedLibrary:
        return plain(marked("no installed package provides {0}"));
    case UnknownAccountOrigin:
        return plain(marked("/{0} belongs to account {1}, which no dependency creates"));
    case HookUntrusted:
        return plain(marked("hook {0} was ignored: not owned by root or writable by others"));
    case HookInvalidIgnored:
        return plain(marked("invalid hook {0} was ignored"));
    case HookExecutableMissing:
        return plain(marked("hook {0} was skipped: {1} does not exist"));
    case HookFailed:
        return plain(marked("hook {0} failed"));
    case SysusersUnsupportedLine:
        return plain(marked("{0}, line {1}: lines of type {2} are not supported and were skipped"));
    case InterruptedTransaction:
        return plain(marked("transaction {0} was interrupted and is now marked as failed"));
    case PendingHookNotRun:
        return plain(marked("hook {1} of transaction {0} never ran"));
    case BackupSavedAsNew:
        return plain(marked("/{0} was modified; the new version was saved as /{0}.kpbnew"));
    case BackupSavedAsSave:
        return plain(marked("/{0} was modified and was kept as /{0}.kpbsave"));
    case DirectoryAttributesDiffer:
        return plain(
            marked("directory /{0} already exists with another owner or mode; it was kept"));
    case InstallScriptSkipped:
        return plain(marked("the install script of {0} was skipped: there is no bash in the root"));
    case FileNotRemoved:
        return with_errno(marked("/{0} could not be removed and was left on disk: {1}"), second);
    case WalNotEmptied:
        return plain(marked("the database journal could not be emptied, because another "
                            "program is reading the database"));
    case PostTransactionIncomplete:
        return plain(marked("transaction {0} is done, but its last steps could not run; its "
                            "hooks stay pending"));
    case CheckpointFailed:
        return plain(marked("the database journal could not be emptied: {0}"));
    case InstallScriptFailed:
        return plain(marked("{1} of the install script of {0} failed"));

    case VerifyMissing:
        return plain(marked("{0} is missing"));
    case VerifyTypeDiffers:
        return plain(marked("{0}: type differs (expected {1}, found {2})"));
    case VerifyModeDiffers:
        return plain(marked("{0}: mode differs (expected {1}, found {2})"));
    case VerifyOwnerDiffers:
        return plain(marked("{0}: owner differs (expected UID {1}, found {2})"));
    case VerifyGroupDiffers:
        return plain(marked("{0}: group differs (expected GID {1}, found {2})"));
    case VerifySizeDiffers:
        return plain(marked("{0}: size differs (expected {1} bytes, found {2})"));
    case VerifyContentDiffers:
        return plain(marked("{0}: contents differ"));
    case VerifyCapabilitiesDiffer:
        return plain(marked("{0}: capabilities differ (expected {1})"));
    case VerifyLinkTargetDiffers:
        return plain(marked("{0}: link target differs (expected {1}, found {2})"));
    case VerifyBackupModified:
        return plain(marked("{0}: modified (backup file)"));
    case VerifyUserMoved:
        return plain(marked("user {0} was UID {1} at installation and is now UID {2}"));
    case VerifyGroupMoved:
        return plain(marked("group {0} was GID {1} at installation and is now GID {2}"));
    case VerifyUserMissing:
        return plain(marked("user {0} no longer exists"));
    case VerifyGroupMissing:
        return plain(marked("group {0} no longer exists"));
    case VerifyUnreadable:
        return with_errno(marked("{0} could not be verified: {1}"), second);
    case CacheEntryNotRemoved:
        return with_errno(marked("cannot remove {0}: {1}"), second);
    }
    return plain(marked("unknown warning"));
}

std::string describe(const core::Warning& warning) {
    return render(warning_message(warning.code()), warning.params());
}

} // namespace kpb::i18n
