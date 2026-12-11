// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace kpb::core {

/// Identifies what went wrong. Codes carry no text: the frontend translates them
/// into a message for the user (D58, D59).
enum class ErrorCode : std::uint8_t {
    // version module
    InvalidEpoch,
    InvalidPkgver,
    InvalidPkgrel,
    MissingPkgrel,
    InvalidConstraint,

    // fs module
    FileOpenFailed,  ///< Params: path, errno.
    FileReadFailed,  ///< Params: path, errno.
    FileWriteFailed, ///< Params: path, errno.

    // accounts module (D15, D31, D96-D98)
    SysusersInvalidLine,  ///< Params: file, line.
    SysusersInvalidField, ///< Params: file, line, field.
    LoginDefsInvalid,     ///< Params: key, value.
    AccountsLockTimeout,  ///< Params: lock file.
    AccountsIdConflict,   ///< A fixed ID belongs to another account. Params: name, id.
    AccountsUnknownGroup, ///< Params: user, group.
    AccountsUnknownUser,  ///< An m line names a user that does not exist. Params: user, group.
    AccountsIdsExhausted, ///< No free ID in the system range. Params: name.

    // hooks module (D27, D56, D100-D103)
    HookInvalidLine,  ///< Params: hook file, line.
    HookInvalidField, ///< Params: hook file, line, key.
    HookMissingField, ///< Params: hook file, section or key.
    HookFailed,       ///< A PreTransaction hook with AbortOnFail failed. Params: hook file.

    // process module
    ProcessStartFailed, ///< Params: program, errno.
    ProcessFailed,      ///< Exited with a non-zero status. Params: program, exit status.
    ProcessKilled,      ///< Ended by a signal. Params: program, signal number.

    // db module
    DirectoryCreationFailed, ///< Params: directory, errno.
    LockBusy,                ///< Another transaction holds the lock. Params: lock file.
    LockFailed,              ///< The lock could not be taken. Params: lock file, errno.
    DatabaseDirectoryUnsafe, ///< Not ours, or writable by others (D181). Params: directory.
    DatabaseNotFound,        ///< Read-only open of a missing database. Params: file.
    DatabaseOpenFailed,      ///< Params: file, SQLite message.
    DatabaseQueryFailed,     ///< Params: SQLite message.
    DatabaseTooNew,          ///< Params: file, schema version found, newest known version.
    DatabaseOutdated,        ///< Read-only open needs a migration. Params: file, version found.
    DatabaseBackupFailed,    ///< Params: backup file, SQLite message.
    DatabaseMigrationFailed, ///< Params: file, SQLite message.
    DatabaseInvalidValue, ///< A stored value is not one the schema allows. Params: column, value.
    PackageNotFound,      ///< Params: package name.
    TransactionNotFound,  ///< Params: transaction id.

    // package module: .KPKGINFO (D81)
    PackageInfoUnsupportedFormat, ///< Params: format value.
    PackageInfoInvalidLine,       ///< Not "key = value", not UTF-8, or empty. Params: line.
    PackageInfoUnknownKey,        ///< Params: line, key.
    PackageInfoDuplicateKey,      ///< A single-valued key repeated. Params: line, key.
    PackageInfoMissingKey,        ///< Params: key.
    PackageInfoInvalidValue,      ///< Params: line, key, value.

    // package module: .FILES (D82)
    ManifestInvalidLine,   ///< Wrong number of fields or empty line. Params: line.
    ManifestInvalidField,  ///< Params: line, field name.
    ManifestOutOfOrder,    ///< Paths not in strictly increasing byte order. Params: line.
    ManifestMissingParent, ///< Params: line, path.

    // crypto module
    HashFailed, ///< OpenSSL could not compute a hash.

    // package module: reading .kpkg.tar.zst (D52, D53, D83-D85)
    PackageArchiveFailed,    ///< libarchive failed. Params: file, libarchive message.
    PackageInvalidContainer, ///< Params: file, "compression" or "format".
    PackageMissingMetadata,  ///< Not where it must be. Params: ".KPKGINFO" or ".FILES".
    PackageMetadataTooLarge, ///< Params: metadata entry name.
    PackageForbiddenEntry,   ///< Hardlink, device, FIFO or socket. Params: path.
    PackageManifestMismatch, ///< Params: path, field.
    PackageUnlistedEntry,    ///< In the archive but not in .FILES. Params: path.
    PackageMissingEntry,     ///< In .FILES but not in the archive. Params: path.
    PackageHashMismatch,     ///< Params: path.
    PackagePayloadConsumed,  ///< The payload of a package can be read only once.

    // package module: writing .kpkg.tar.zst (D50, D53)
    PackageInvalidSourcePath, ///< A path in $pkgdir breaks the path rules. Params: path.
    PackageSourceChanged,     ///< A file changed after it was scanned. Params: path.
    PackageInvalidContents,   ///< Metadata or manifest given to the writer is invalid.
    PackageWriteFailed,       ///< Params: file, libarchive message or errno.
    InvalidCapabilities,      ///< Not in cap_from_text(3) notation. Params: text.

    // package module: post-processing (docs/spec/kpbuild.md)
    PackageForbiddenPath,         ///< Inside a forbidden directory (D88). Params: path.
    PackageUndeclaredPrivilege,   ///< D16. Params: path, "setuid", "setgid" or "caps".
    PackageAttributesPathMissing, ///< An attrs path not in $pkgdir. Params: path.
    PackageInvalidAttributes,     ///< Params: path, key.
    PackageInvalidBackup,         ///< Missing or not a regular file (D50). Params: path.
    PackagePrivilegedFileUnsafe,  ///< In a directory not only root can change (D205). Params: path,
                                  ///< directory.
    PackageElfInArchitectureIndependent, ///< ELF in an "any" package (D50). Params: path.
    PackageInvalidSoname, ///< Not expressible as so:<soname> (D69). Params: path, soname.

    // transaction module: reading and planning (docs/arquitetura.md, D104-D118)
    PackageArchitectureMismatch, ///< D104. Params: file, package arch, machine.
    PackageChangedOnDisk,        ///< Differs between the two reads (D105). Params: file.
    TransactionDuplicatePackage, ///< D106. Params: package name.
    PackageAlreadyInstalled,     ///< Same version without --reinstall. Params: name, version.
    PackageOlderThanInstalled,   ///< Without --downgrade. Params: name, installed, new.
    TransactionHasProblems,      ///< A plan with problems cannot be executed.

    // transaction module: problems a plan reports (exit code 4)
    UnsatisfiedDependency, ///< Params: package, dependency.
    BrokenDependency,   ///< An installed package would lose it (D107). Params: package, dependency.
    PackageConflict,    ///< D108. Params: package, conflicting package, conflict.
    FileOwnedByPackage, ///< D52. Params: path, package, owner.
    FileExistsOnDisk,   ///< Exists without an owner (D52). Params: path, package.
    FileInTwoPackages,  ///< D109. Params: path, package, other package.
    FileTypeMismatch,   ///< Disk type differs from the package (D52, D110). Params: path, package.
    UnknownUser,        ///< D15. Params: package, user.
    UnknownGroup,       ///< D15. Params: package, group.

    // transaction module: execution
    InstallScriptFailed, ///< A pre_* function failed (D17). Params: package, function.
    SymlinkOnPath,       ///< A directory on the way is a symlink (D110, D181). Params: path.
    PathChangedDuringTransaction, ///< Moved or replaced after the extraction (D200). Params: path.
    FileRenameFailed,             ///< Params: path, errno.
    FileRemoveFailed,             ///< Params: path, errno.
    FileAttributesFailed,         ///< chown, chmod or capabilities. Params: path, errno.
    SyncFailed,                   ///< syncfs (D112). Params: root, errno.

    // recipe module (docs/spec/kpbuild.md, D119-D122)
    RecipeSourceFailed,           ///< bash could not source the KPBUILD. Params: KPBUILD file.
    RecipeInvalidDump,            ///< kpbuild-dump wrote something unexpected.
    RecipeMissingVariable,        ///< Params: variable.
    RecipeWrongType,              ///< Params: variable, "string" or "array" (what it must be).
    RecipeInvalidValue,           ///< Params: variable, value.
    RecipeDuplicateValue,         ///< Params: variable, value.
    RecipeMissingFile,            ///< Not a file of the recipe directory. Params: variable, name.
    RecipeChecksumCount,          ///< Params: number of sources, number of sha256sums.
    RecipeMissingPackageFunction, ///< package() is the one phase every KPBUILD must define.
    RecipeArchitectureMismatch,   ///< D122. Params: machine.

    // fetch module (D123-D125)
    SourceHashMismatch,   ///< Params: source name, file checked.
    SourceDownloadFailed, ///< Params: URL, reason given by the downloader.

    // build module (docs/spec/kpbuild.md, D126-D132)
    SourceExtractionFailed,   ///< Params: source name, libarchive message or bad entry path.
    BuildDirectoryFailed,     ///< mkdtemp under BUILDDIR failed. Params: BUILDDIR, errno.
    BuildRecipeSpecialFile,   ///< FIFO, device or socket in the recipe (D131). Params: path.
    BuildMissingDependencies, ///< Params: every dependency that is not installed.
    BuildPhaseFailed,         ///< Params: phase function.
    BuildOutputUnsafe,        ///< Not a plain file of the build (D185). Params: path.
    BuildUserMissing,         ///< The build user does not exist (D14). Params: user.
    BuildWorkerFailed,        ///< The unprivileged build process died or answered badly.

    // config module (D148-D150)
    ConfigInvalidLine,  ///< Not "KEY = value". Params: file, line number.
    ConfigUnknownKey,   ///< Params: file, line number, key.
    ConfigDuplicateKey, ///< Params: file, line number, key.
    ConfigInvalidValue, ///< Params: file, key, value.

    // process module: privileges (docs/arquitetura.md, 2.2)
    PrivilegeDropFailed, ///< Params: errno.
};

} // namespace kpb::core
