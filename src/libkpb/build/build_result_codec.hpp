// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <string_view>

#include "build/build_steps.hpp"
#include "core/expected.hpp"

namespace kpb::build {

/// The result of run_build_steps() as bytes, so that the unprivileged build
/// process can hand it to the process that called it (D48).
[[nodiscard]] std::string encode_build_result(const core::Expected<BuiltPackage>& result);

/// The inverse of encode_build_result(). Bytes it did not produce (a build
/// process that died halfway) are BuildWorkerFailed.
[[nodiscard]] core::Expected<BuiltPackage> decode_build_result(std::string_view bytes);

} // namespace kpb::build
