// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

#include "core/error.hpp"
#include "i18n/message_source.hpp"

namespace kpb::i18n {

/// The English source message of an error code (D58, D59).
[[nodiscard]] MessageSource error_message(core::ErrorCode code) noexcept;

/// The error as a translated sentence for the user.
[[nodiscard]] std::string describe(const core::Error& error);

} // namespace kpb::i18n
