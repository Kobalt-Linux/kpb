// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

#include "core/expected.hpp"
#include "verify/finding.hpp"

namespace kpb::verify {

/// What `kpb verify [name...]` asks for (D161).
struct VerifyRequest {
    std::filesystem::path root = "/";
    std::vector<std::string> names; ///< Empty: every installed package.
};

/// What was checked and what was found, packages by name and paths in order.
struct VerifyReport {
    std::size_t packages = 0;
    std::size_t paths = 0;
    std::vector<Finding> findings;
};

/// Compares installed packages with the disk and the accounts of the root
/// (D161-D166). It only reads: no lock is taken (D166), nothing is recorded,
/// and it works without root (D12, D165). A name that is not installed is
/// PackageNotFound.
[[nodiscard]] core::Expected<VerifyReport> verify_packages(const VerifyRequest& request);

} // namespace kpb::verify
