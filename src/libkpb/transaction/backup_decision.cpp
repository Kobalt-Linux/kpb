// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/backup_decision.hpp"

namespace kpb::transaction {

BackupAction decide_backup(const BackupState& state) {
    if (!state.on_disk) {
        return BackupAction::Install; // new, or deleted by the administrator
    }
    if (!state.installed) {
        return BackupAction::WriteNew; // already on disk without an owner
    }
    if (*state.on_disk == *state.installed) {
        return BackupAction::Install; // not modified
    }
    if (*state.on_disk == state.incoming || state.incoming == *state.installed) {
        return BackupAction::Keep;
    }
    return BackupAction::WriteNew;
}

} // namespace kpb::transaction
