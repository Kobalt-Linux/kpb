// SPDX-License-Identifier: GPL-3.0-or-later
#include "exit_status.hpp"

namespace kpb::cli {

ExitStatus exit_status_for(const core::Error& error) noexcept {
    using enum core::ErrorCode;
    switch (error.code()) {
    case LockBusy:
        return ExitStatus::LockBusy;
    case TransactionHasProblems:
    case UnsatisfiedDependency:
    case BrokenDependency:
    case PackageConflict:
    case FileOwnedByPackage:
    case FileExistsOnDisk:
    case FileInTwoPackages:
    case FileTypeMismatch:
    case UnknownUser:
    case UnknownGroup:
    case BuildMissingDependencies:
        return ExitStatus::Refused;
    default:
        return ExitStatus::Failure;
    }
}

} // namespace kpb::cli
