// SPDX-License-Identifier: GPL-3.0-or-later
#include "i18n/warning_messages.hpp"

#include "i18n/translation.hpp"

namespace kpb::i18n {

MessageSource warning_message(core::WarningCode code) noexcept {
    using enum core::WarningCode;
    switch (code) {
    case HardlinkConverted:
        return plain(marked("hard link {0} was stored as a symbolic link to {1}"));
    case ExtendedAttributeDiscarded:
        return plain(marked("extended attribute {1} of {0} was discarded"));
    case BuildDirectoryReference:
        return plain(marked("{0} contains the path of the build directory"));
    case FixedPathLibrary:
        return plain(marked("{0} needs {1} by path; it is not a so: dependency"));
    case UnprovidedLibrary:
        return plain(marked("no installed package provides {0}"));
    case UnknownAccountOrigin:
        return plain(marked("{0} belongs to account {1}, which no dependency creates"));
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
        return plain(marked("{0} was modified; the new version was saved as {0}.kpbnew"));
    case BackupSavedAsSave:
        return plain(marked("{0} was modified and was kept as {0}.kpbsave"));
    case DirectoryAttributesDiffer:
        return plain(marked("directory {0} already exists with another owner or mode; it was kept"));
    case InstallScriptSkipped:
        return plain(marked("the install script of {0} was skipped: there is no bash in the root"));
    case InstallScriptFailed:
        return plain(marked("{1} of the install script of {0} failed"));
    }
    return plain(marked("unknown warning"));
}

std::string describe(const core::Warning& warning) {
    return render(warning_message(warning.code()), warning.params());
}

} // namespace kpb::i18n
