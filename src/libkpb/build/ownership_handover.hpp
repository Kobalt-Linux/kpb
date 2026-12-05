// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "core/expected.hpp"
#include "process/user_switch.hpp"

namespace kpb::build {

/// Gives a tree that root has just created to the build user (D14, D131):
/// every entry, the top included, is lchown()ed, so symlinks are never followed.
[[nodiscard]] core::Expected<void> hand_over(const std::filesystem::path& tree,
                                             const process::UserIds& user);

/// Creates SRCDEST if it is missing and gives it to the build user, who
/// downloads into it (D48). An existing SRCDEST is left as it is.
[[nodiscard]] core::Expected<void> prepare_source_cache(const std::filesystem::path& cache,
                                                        const process::UserIds& user);

} // namespace kpb::build
