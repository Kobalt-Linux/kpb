// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>

#include "core/warning.hpp"
#include "i18n/message_source.hpp"

namespace kpb::i18n {

/// The English source message of a warning code (D91).
[[nodiscard]] MessageSource warning_message(core::WarningCode code) noexcept;

/// The warning as a translated sentence for the user.
[[nodiscard]] std::string describe(const core::Warning& warning);

} // namespace kpb::i18n
