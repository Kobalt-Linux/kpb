// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::core {

/// Identifies a warning. Like ErrorCode, it carries no text: the frontend
/// translates it (D58, D59, D91).
enum class WarningCode : std::uint8_t {
    // package module: post-processing
    HardlinkConverted,          ///< D24. Params: path, the path it now points to.
    ExtendedAttributeDiscarded, ///< D26. Params: path, attribute name.
    BuildDirectoryReference,    ///< A file embeds the <builddir> path. Params: path.
    FixedPathLibrary,           ///< A NEEDED with "/", left out of so: (D92). Params: path, needed.

    // build module
    UnprovidedLibrary,    ///< No installed package provides it (D37). Params: so: name.
    UnknownAccountOrigin, ///< attrs names an account of unknown origin (D32). Params: path,
                          ///< account.

    // hooks module (D56)
    HookUntrusted,         ///< Not owned by root, or writable by others. Params: path.
    HookInvalidIgnored,    ///< Invalid hook that arrived in this transaction. Params: hook file.
    HookExecutableMissing, ///< Params: hook file, executable.
    HookFailed,            ///< A hook failed without stopping the transaction. Params: hook file.

    // accounts module
    SysusersUnsupportedLine, ///< A line type outside u, g and m (D96). Params: file, line, type.

    // transaction module
    InterruptedTransaction,    ///< Found running and now marked failed (D18, D118). Params: id.
    PendingHookNotRun,         ///< D30, D118. Params: transaction id, hook file.
    BackupSavedAsNew,          ///< The new file went to <path>.kpbnew. Params: path.
    BackupSavedAsSave,         ///< A modified file was kept as <path>.kpbsave. Params: path.
    DirectoryAttributesDiffer, ///< Existing directory left as it is (D110). Params: path.
    InstallScriptSkipped,      ///< No /usr/bin/bash in the root (D115). Params: package.
    InstallScriptFailed,       ///< A post_* function failed (D17). Params: package, function.
    FileNotRemoved,            ///< Left on disk, the removal went on (D191). Params: path, errno.
    WalNotEmptied,             ///< A reader kept the -wal file from being emptied (D54).
    CheckpointFailed,          ///< After the commit (D190). Params: SQLite message.
    PostTransactionIncomplete, ///< Post-commit steps failed; hooks stay pending (D190). Params: id.

    // verify module (D161-D169): what differs between the disk and the database
    VerifyMissing,            ///< Params: path.
    VerifyTypeDiffers,        ///< Params: path, expected type, type found.
    VerifyModeDiffers,        ///< Params: path, expected mode, mode found (octal).
    VerifyOwnerDiffers,       ///< Params: path, expected UID, UID found.
    VerifyGroupDiffers,       ///< Params: path, expected GID, GID found.
    VerifySizeDiffers,        ///< Params: path, expected size, size found.
    VerifyContentDiffers,     ///< The SHA-256 differs. Params: path.
    VerifyCapabilitiesDiffer, ///< Params: path, expected capabilities ("none" if none).
    VerifyLinkTargetDiffers,  ///< Params: path, expected target, target found.
    VerifyBackupModified,     ///< A backup file was edited (D163). Params: path.
    VerifyUserMoved,          ///< D164. Params: user, UID at installation, UID now.
    VerifyGroupMoved,         ///< D164. Params: group, GID at installation, GID now.
    VerifyUserMissing,        ///< The owner no longer exists (D164). Params: user.
    VerifyGroupMissing,       ///< Params: group.
    VerifyUnreadable,         ///< Could not be checked (D165). Params: path, errno.

    // fetch module: cache cleaning (D170-D176)
    CacheEntryNotRemoved, ///< Params: path, errno.
};

} // namespace kpb::core
