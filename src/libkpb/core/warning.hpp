// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <string>
#include <vector>

#include "core/warning_code.hpp"

namespace kpb::core {

/// Something worth telling the user that does not stop the operation (D91).
/// Same shape as Error: a code and the values needed to build the message.
class Warning {
public:
    explicit Warning(WarningCode code, std::vector<std::string> params = {});

    [[nodiscard]] WarningCode code() const noexcept;
    [[nodiscard]] const std::vector<std::string>& params() const noexcept;

private:
    WarningCode code_;
    std::vector<std::string> params_;
};

} // namespace kpb::core
