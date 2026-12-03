// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>

namespace kpb::transaction {

/// A package as the ordering sees it.
struct OrderNode {
    std::vector<std::string> names;        ///< Its name and what it provides.
    std::vector<std::string> dependencies; ///< Names it depends on, without versions.
};

/// Positions of `nodes` with each package after the packages of the list it
/// depends on (D116). Ties and cycles keep the given order, which is the order
/// of the command line.
[[nodiscard]] std::vector<std::size_t> dependency_order(std::span<const OrderNode> nodes);

} // namespace kpb::transaction
