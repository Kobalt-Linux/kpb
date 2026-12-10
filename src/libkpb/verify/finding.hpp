// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <string>

#include "core/warning.hpp"

namespace kpb::verify {

/// How much a finding matters (D163, D165, D167).
enum class FindingKind : std::uint8_t {
    Divergence, ///< The disk or the accounts differ from the database.
    Note,       ///< Expected change, such as an edited backup file (D163).
    Unverified, ///< Could not be checked, such as an unreadable file (D165).
};

/// One thing `kpb verify` found about an installed package. The detail is a
/// code with parameters, translated by the frontend (D58).
struct Finding {
    std::string package;
    FindingKind kind = FindingKind::Divergence;
    core::Warning detail;
};

} // namespace kpb::verify
