// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "hooks/hook.hpp"
#include "hooks/package_change.hpp"

namespace kpb::hooks {

/// Whether a hook fires for the changes of a transaction, and on what.
///
/// A hook fires if any of its triggers matches (docs/spec/hooks.md): one of the
/// trigger's operations and one of its targets, with fnmatch without
/// FNM_PATHNAME and "last match wins" for '!' (D102). Returns the matched
/// targets, sorted and without repetitions, or nothing if the hook does not fire.
[[nodiscard]] std::optional<std::vector<std::string>>
match_hook(const Hook& hook, std::span<const PackageChange> changes);

} // namespace kpb::hooks
