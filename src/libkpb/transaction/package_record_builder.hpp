// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

#include "accounts/account_files.hpp"
#include "core/expected.hpp"
#include "db/install_reason.hpp"
#include "db/package_record.hpp"
#include "transaction/inspected_package.hpp"

namespace kpb::transaction {

/// What the database records for a package besides its own files.
struct RecordDetails {
    db::InstallReason reason = db::InstallReason::Explicit;
    std::int64_t install_date = 0; ///< Unix time.
};

/// The database record of a package being installed from a file: origin
/// "local" (D43), owners by name and by the number resolved in the root (D15),
/// and each backup path with the hash of the file in the package (D54).
[[nodiscard]] core::Expected<db::PackageRecord>
build_package_record(const InspectedPackage& package, const accounts::AccountFiles& accounts,
                     const RecordDetails& details);

} // namespace kpb::transaction
