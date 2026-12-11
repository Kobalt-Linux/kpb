// SPDX-License-Identifier: GPL-3.0-or-later
#include "i18n/error_messages.hpp"

#include "i18n/translation.hpp"

namespace kpb::i18n {

namespace {

constexpr std::size_t second = 1;
constexpr std::size_t first = 0;

MessageSource version_message(core::ErrorCode code) noexcept {
    using enum core::ErrorCode;
    switch (code) {
    case InvalidEpoch:
        return plain(marked("invalid epoch in version {0}"));
    case InvalidPkgver:
        return plain(marked("invalid pkgver in version {0}"));
    case InvalidPkgrel:
        return plain(marked("invalid pkgrel in version {0}"));
    case MissingPkgrel:
        return plain(marked("version {0} has no pkgrel"));
    default:
        return plain(marked("invalid version constraint {0}"));
    }
}

} // namespace

// One case per code keeps the table complete: -Wswitch reports a code without a
// message. The grouping follows error_code.hpp.
// NOLINTNEXTLINE(readability-function-size): a flat table reads best.
MessageSource error_message(core::ErrorCode code) noexcept {
    using enum core::ErrorCode;
    switch (code) {
    case InvalidEpoch:
    case InvalidPkgver:
    case InvalidPkgrel:
    case MissingPkgrel:
    case InvalidConstraint:
        return version_message(code);

    case FileOpenFailed:
        return with_errno(marked("cannot open {0}: {1}"), second);
    case FileReadFailed:
        return with_errno(marked("cannot read {0}: {1}"), second);
    case FileWriteFailed:
        return with_errno(marked("cannot write {0}: {1}"), second);

    case SysusersInvalidLine:
        return plain(marked("{0}, line {1}: invalid sysusers.d line"));
    case SysusersInvalidField:
        return plain(marked("{0}, line {1}: invalid {2}"));
    case LoginDefsInvalid:
        return plain(marked("invalid {0} in login.defs: {1}"));
    case AccountsLockTimeout:
        return plain(marked("timed out waiting for the account files lock {0}"));
    case AccountsIdConflict:
        return plain(marked("cannot create {0}: ID {1} belongs to another account"));
    case AccountsUnknownGroup:
        return plain(marked("cannot create user {0}: group {1} does not exist"));
    case AccountsUnknownUser:
        return plain(marked("cannot add user {0} to group {1}: the user does not exist"));
    case AccountsIdsExhausted:
        return plain(marked("cannot create {0}: no free system ID"));

    case HookInvalidLine:
        return plain(marked("hook {0}, line {1}: invalid line"));
    case HookInvalidField:
        return plain(marked("hook {0}, line {1}: invalid {2}"));
    case HookMissingField:
        return plain(marked("hook {0}: missing {1}"));
    case HookFailed:
        return plain(marked("hook {0} failed and stopped the transaction"));

    case ProcessStartFailed:
        return with_errno(marked("cannot run {0}: {1}"), second);
    case ProcessFailed:
        return plain(marked("{0} exited with status {1}"));
    case ProcessKilled:
        return plain(marked("{0} was killed by signal {1}"));

    case DirectoryCreationFailed:
        return with_errno(marked("cannot create directory {0}: {1}"), second);
    case LockBusy:
        return plain(marked("another transaction is running (lock {0} is held)"));
    case LockFailed:
        return with_errno(marked("cannot lock {0}: {1}"), second);
    case DatabaseDirectoryUnsafe:
        return plain(marked("{0} must belong to the user running the KPB and not be "
                            "writable by others"));
    case DatabaseNotFound:
        return plain(marked("database {0} does not exist"));
    case DatabaseOpenFailed:
        return plain(marked("cannot open database {0}: {1}"));
    case DatabaseQueryFailed:
        return plain(marked("database query failed: {0}"));
    case DatabaseTooNew:
        return plain(marked("database {0} has schema version {1}, newer than {2}; update kpb"));
    case DatabaseOutdated:
        return plain(marked("database {0} (schema version {1}) must be migrated; run as root"));
    case DatabaseBackupFailed:
        return plain(marked("cannot back the database up to {0}: {1}"));
    case DatabaseMigrationFailed:
        return plain(marked("cannot migrate database {0}: {1}"));
    case DatabaseInvalidValue:
        return plain(marked("the database holds an invalid {0}: {1}"));
    case PackageNotFound:
        return plain(marked("package {0} is not installed"));
    case TransactionNotFound:
        return plain(marked("transaction {0} does not exist"));

    case PackageInfoUnsupportedFormat:
        return plain(marked("unsupported package format {0}"));
    case PackageInfoInvalidLine:
        return plain(marked(".KPKGINFO, line {0}: invalid line"));
    case PackageInfoUnknownKey:
        return plain(marked(".KPKGINFO, line {0}: unknown key {1}"));
    case PackageInfoDuplicateKey:
        return plain(marked(".KPKGINFO, line {0}: repeated key {1}"));
    case PackageInfoMissingKey:
        return plain(marked(".KPKGINFO: missing {0}"));
    case PackageInfoInvalidValue:
        return plain(marked(".KPKGINFO, line {0}: invalid {1}: {2}"));

    case ManifestInvalidLine:
        return plain(marked(".FILES, line {0}: invalid line"));
    case ManifestInvalidField:
        return plain(marked(".FILES, line {0}: invalid {1}"));
    case ManifestOutOfOrder:
        return plain(marked(".FILES, line {0}: paths are out of order"));
    case ManifestMissingParent:
        return plain(marked(".FILES, line {0}: the parent directory of /{1} is missing"));
    case HashFailed:
        return plain(marked("cannot compute a hash"));

    case PackageArchiveFailed:
        return plain(marked("cannot read package {0}: {1}"));
    case PackageInvalidContainer:
        return plain(marked("{0} is not a package: invalid {1}"));
    case PackageMissingMetadata:
        return plain(marked("the package has no valid {0}"));
    case PackageMetadataTooLarge:
        return plain(marked("{0} in the package is too large"));
    case PackageForbiddenEntry:
        return plain(marked("the package contains /{0}, of a type packages cannot hold"));
    case PackageManifestMismatch:
        return plain(marked("/{0} does not match its {1} in .FILES"));
    case PackageUnlistedEntry:
        return plain(marked("/{0} is in the package but not in .FILES"));
    case PackageMissingEntry:
        return plain(marked("/{0} is in .FILES but not in the package"));
    case PackageHashMismatch:
        return plain(marked("the contents of /{0} do not match .FILES"));
    case PackagePayloadConsumed:
        return plain(marked("the package contents were already read"));

    case PackageInvalidSourcePath:
        return plain(marked("invalid path in the package directory: /{0}"));
    case PackageSourceChanged:
        return plain(marked("/{0} changed while the package was being made"));
    case PackageInvalidContents:
        return plain(marked("invalid package metadata or manifest"));
    case PackageWriteFailed:
        return plain(marked("cannot write package {0}: {1}"));
    case InvalidCapabilities:
        return plain(marked("invalid capabilities: {0}"));

    case PackageForbiddenPath:
        return plain(marked("packages cannot install /{0}"));
    case PackageUndeclaredPrivilege:
        return plain(marked("/{0} has {1}, which the recipe does not declare in attrs"));
    case PackageAttributesPathMissing:
        return plain(marked("attrs names /{0}, which the package does not contain"));
    case PackageInvalidAttributes:
        return plain(marked("invalid {1} in the attrs of /{0}"));
    case PackagePrivilegedFileUnsafe:
        return plain(marked("/{0} has setuid, setgid or capabilities, but /{1} can be changed "
                            "by someone other than root"));
    case PackageInvalidBackup:
        return plain(marked("backup names /{0}, which is not a regular file of the package"));
    case PackageElfInArchitectureIndependent:
        return plain(marked("/{0} is an ELF file in an architecture-independent package"));
    case PackageInvalidSoname:
        return plain(marked("/{0} has a soname that cannot be a so: name: {1}"));

    case PackageArchitectureMismatch:
        return plain(marked("{0} is built for {1}, but this machine is {2}"));
    case PackageChangedOnDisk:
        return plain(marked("{0} changed while it was being installed"));
    case TransactionDuplicatePackage:
        return plain(marked("package {0} appears twice in the transaction"));
    case PackageAlreadyInstalled:
        return plain(marked("{0} {1} is already installed; use --reinstall"));
    case PackageOlderThanInstalled:
        return plain(marked("{0} {2} is older than the installed {1}; use --downgrade"));
    case TransactionHasProblems:
        return plain(marked("the transaction has problems and was not run"));
    case UnsatisfiedDependency:
        return plain(marked("{0} needs {1}, which is not installed"));
    case BrokenDependency:
        return plain(marked("{0} needs {1}, which this transaction removes"));
    case PackageConflict:
        return plain(marked("{0} conflicts with {1} ({2})"));
    case FileOwnedByPackage:
        return plain(marked("{1} would overwrite /{0}, which belongs to {2}"));
    case FileExistsOnDisk:
        return plain(marked("{1} would overwrite /{0}, which exists on disk"));
    case FileInTwoPackages:
        return plain(marked("/{0} is in both {1} and {2}"));
    case FileTypeMismatch:
        return plain(marked("/{0} on disk is not of the type {1} installs"));
    case PathChangedDuringTransaction:
        return plain(marked("/{0} was moved or replaced during the transaction; nothing was "
                            "installed"));
    case SymlinkOnPath:
        return plain(marked("a directory on the way to /{0} is a symbolic link, "
                            "which the KPB never writes or removes through"));
    case UnknownUser:
        return plain(marked("{0} needs user {1}, which does not exist"));
    case UnknownGroup:
        return plain(marked("{0} needs group {1}, which does not exist"));
    case InstallScriptFailed:
        return plain(marked("{1} of the install script of {0} failed"));
    case FileRenameFailed:
        return with_errno(marked("cannot rename {0}: {1}"), second);
    case FileRemoveFailed:
        return with_errno(marked("cannot remove {0}: {1}"), second);
    case FileAttributesFailed:
        return with_errno(marked("cannot set the owner, mode or capabilities of {0}: {1}"), second);
    case SyncFailed:
        return with_errno(marked("cannot sync {0}: {1}"), second);

    case RecipeSourceFailed:
        return plain(marked("bash could not read {0}"));
    case RecipeInvalidDump:
        return plain(marked("the recipe could not be read"));
    case RecipeMissingVariable:
        return plain(marked("the recipe does not set {0}"));
    case RecipeWrongType:
        return plain(marked("{0} must be a {1} in the recipe"));
    case RecipeInvalidValue:
        return plain(marked("invalid {0} in the recipe: {1}"));
    case RecipeDuplicateValue:
        return plain(marked("{1} is repeated in {0}"));
    case RecipeMissingFile:
        return plain(marked("{0} names {1}, which is not a file of the recipe directory"));
    case RecipeChecksumCount:
        return plain(marked("the recipe has {0} sources but {1} sha256sums"));
    case RecipeMissingPackageFunction:
        return plain(marked("the recipe does not define package()"));
    case RecipeArchitectureMismatch:
        return plain(marked("the recipe does not support this machine ({0})"));
    case SourceHashMismatch:
        return plain(marked("source {0} does not match its sha256sum ({1})"));
    case SourceDownloadFailed:
        return plain(marked("cannot download {0}: {1}"));
    case SourceExtractionFailed:
        return plain(marked("cannot extract source {0}: {1}"));
    case BuildDirectoryFailed:
        return with_errno(marked("cannot create a build directory in {0}: {1}"), second);
    case BuildRecipeSpecialFile:
        return plain(marked("the recipe directory holds a special file: {0}"));
    case BuildMissingDependencies:
        return listing(marked("missing build dependencies: {0}"));
    case BuildPhaseFailed:
        return plain(marked("{0}() failed"));
    case BuildOutputUnsafe:
        return plain(marked("{0} is not a plain file of the build; it was not delivered"));
    case BuildUserMissing:
        return plain(marked("build user {0} does not exist; it comes with the "
                            "kobalt-filesystem package"));
    case BuildWorkerFailed:
        return plain(marked("the build process failed unexpectedly"));

    case ConfigInvalidLine:
        return plain(marked("{0}, line {1}: expected KEY = value"));
    case ConfigUnknownKey:
        return plain(marked("{0}, line {1}: unknown key {2}"));
    case ConfigDuplicateKey:
        return plain(marked("{0}, line {1}: repeated key {2}"));
    case ConfigInvalidValue:
        return plain(marked("{0}: invalid {1}: {2}"));

    case PrivilegeDropFailed:
        return with_errno(marked("cannot drop root privileges: {0}"), first);
    }
    return plain(marked("unknown error"));
}

std::string describe(const core::Error& error) {
    return render(error_message(error.code()), error.params());
}

} // namespace kpb::i18n
