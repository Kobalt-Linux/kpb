// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <vector>

#include "accounts/sysusers_entry.hpp"
#include "core/error.hpp"
#include "core/expected.hpp"
#include "core/warning.hpp"
#include "db/install_reason.hpp"
#include "db/package_record.hpp"
#include "db/transaction_item.hpp"
#include "hooks/hook.hpp"
#include "hooks/package_change.hpp"
#include "transaction/hook_phase.hpp"
#include "transaction/inspected_package.hpp"
#include "transaction/install_options.hpp"
#include "transaction/privileged_file.hpp"
#include "transaction/transaction_history.hpp"
#include "transaction/transaction_result.hpp"
#include "transaction/transaction_session.hpp"

namespace kpb::transaction {

/// Installs or upgrades packages from files (docs/arquitetura.md, section 5.1).
///
/// plan() runs steps 1 to 5: it takes the lock and checks everything without
/// changing the system. The caller can then show items(), problems() and
/// warnings(), ask for confirmation, and call execute() for steps 6 to 12. The
/// lock is held from plan() until the object is destroyed.
class InstallTransaction {
public:
    /// Fails for errors that stop the command (unreadable or invalid package, lock
    /// busy, same or older version without --reinstall or --downgrade, invalid
    /// installed hook). Failed checks are not errors: they are problems().
    [[nodiscard]] static core::Expected<InstallTransaction> plan(InstallOptions options);

    /// What will happen to each package, in execution order (D116).
    [[nodiscard]] const std::vector<db::TransactionItem>& items() const noexcept;

    /// Failed checks (dependencies, conflicts, files, owners). While there is any,
    /// execute() refuses to run.
    [[nodiscard]] const std::vector<core::Error>& problems() const noexcept;

    [[nodiscard]] const std::vector<core::Warning>& warnings() const noexcept;

    /// Files the packages install with setuid, setgid or capabilities (D186).
    [[nodiscard]] std::vector<PrivilegedFile> privileged_files() const;

    /// Steps 6 to 12. Can be called once.
    [[nodiscard]] core::Expected<TransactionResult> execute();

private:
    /// What the plan decided for one package.
    struct Decision {
        std::optional<db::PackageRecord> installed;
        db::InstallReason reason = db::InstallReason::Explicit;
    };

    InstallTransaction(InstallOptions options, TransactionSession session);

    [[nodiscard]] core::Expected<void> inspect_packages();
    [[nodiscard]] core::Expected<void> decide();
    /// Upgrade, reinstall or downgrade against the installed version; returns the reason.
    [[nodiscard]] core::Expected<db::InstallReason>
    compare_with_installed(const package::PackageInfo& info, const db::PackageRecord& installed,
                           db::TransactionItem& item) const;
    [[nodiscard]] core::Expected<void> check();
    [[nodiscard]] core::Expected<void> check_relations();
    [[nodiscard]] core::Expected<void> check_files_and_owners();

    [[nodiscard]] core::Expected<void> apply(TransactionHistory& history);
    [[nodiscard]] core::Expected<void> run_pre_steps();
    [[nodiscard]] core::Expected<void> extract();
    [[nodiscard]] core::Expected<void> remove_old_versions();
    [[nodiscard]] core::Expected<void> record(TransactionHistory& history);
    [[nodiscard]] core::Expected<void> run_post_steps(TransactionHistory& history);

    [[nodiscard]] std::vector<hooks::PackageChange> package_changes() const;
    void add_problems(std::vector<core::Error> found);

    InstallOptions options_;
    TransactionSession session_;
    std::vector<InspectedPackage> packages_; ///< In execution order.
    std::vector<Decision> decisions_;        ///< Same order as packages_.
    std::vector<db::TransactionItem> items_; ///< Same order as packages_.
    std::vector<accounts::SysusersEntry> declared_accounts_;
    std::vector<hooks::Hook> hooks_before_;
    std::vector<FiredHook> hooks_after_;
    std::vector<core::Error> problems_;
    std::vector<core::Warning> warnings_;
    bool executed_ = false;
};

} // namespace kpb::transaction
