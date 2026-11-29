// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>

#include "db/relation_kind.hpp"

namespace kpb::db {

/// One row of the relations table.
///
/// The operator and version are kept as text ("<=", "2.40") so that the db
/// module stays independent of the version module; whoever evaluates them
/// parses them (docs/spec/versoes.md).
struct RelationRecord {
    RelationKind kind = RelationKind::Depends;
    std::string name;
    std::optional<std::string> op;      ///< Present together with version.
    std::optional<std::string> version; ///< Absent for a bare name.
    std::optional<std::string> note;    ///< The reason given in an optdepends entry.
};

} // namespace kpb::db
