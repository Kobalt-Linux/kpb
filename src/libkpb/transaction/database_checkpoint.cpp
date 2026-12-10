// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/database_checkpoint.hpp"

#include <string>
#include <vector>

namespace kpb::transaction {

std::optional<core::Warning> checkpoint_after_commit(db::Database& database) {
    const auto emptied = database.checkpoint();
    if (!emptied) {
        const auto& params = emptied.error().params();
        return core::Warning(core::WarningCode::CheckpointFailed,
                             {params.empty() ? std::string{} : params.back()});
    }
    if (!*emptied) {
        return core::Warning(core::WarningCode::WalNotEmptied, {});
    }
    return std::nullopt;
}

} // namespace kpb::transaction
