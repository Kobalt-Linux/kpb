// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/install_transaction.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>

#include "accounts/account_setup.hpp"
#include "db/package_store.hpp"
#include "db/sql_transaction.hpp"
#include "db/transaction_log.hpp"
#include "hooks/hook_loader.hpp"
#include "transaction/backup_decision.hpp"
#include "transaction/database_checkpoint.hpp"
#include "transaction/dependency_check.hpp"
#include "transaction/dependency_view.hpp"
#include "transaction/disk_hash.hpp"
#include "transaction/file_conflict_check.hpp"
#include "transaction/file_removal.hpp"
#include "transaction/host_architecture.hpp"
#include "transaction/install_script_runner.hpp"
#include "transaction/owner_resolution.hpp"
#include "transaction/package_inspection.hpp"
#include "transaction/package_order.hpp"
#include "transaction/package_record_builder.hpp"
#include "transaction/package_stager.hpp"
#include "transaction/relation_conversion.hpp"
#include "transaction/root_sync.hpp"
#include "transaction/staged_changes.hpp"
#include "version/version_comparison.hpp"

namespace kpb::transaction {

namespace {

using PathSet = std::set<std::string, std::less<>>;

std::unexpected<core::Error> error(core::ErrorCode code, std::vector<std::string> params) {
    return std::unexpected(core::Error(code, std::move(params)));
}

void append(std::vector<core::Warning>& to, std::vector<core::Warning> from) {
    std::ranges::move(from, std::back_inserter(to));
}

/// The .INSTALL function of each step, and its arguments (docs/spec/pacote.md, D114).
struct ScriptStep {
    std::string function;
    std::vector<std::string> arguments;
};

ScriptStep script_step(std::string_view phase, const db::TransactionItem& item) {
    if (item.action == db::TransactionAction::Install) {
        return {.function = std::string(phase) + "_install",
                .arguments = {item.new_version.value_or("")}};
    }
    return {.function = std::string(phase) + "_upgrade",
            .arguments = {item.new_version.value_or(""), item.old_version.value_or("")}};
}

/// Reinstall and downgrade are what --reinstall and --downgrade allowed (D114).
db::TransactionAction action_for(std::weak_ordering new_against_installed) {
    if (new_against_installed == std::weak_ordering::greater) {
        return db::TransactionAction::Upgrade;
    }
    if (new_against_installed == std::weak_ordering::less) {
        return db::TransactionAction::Downgrade;
    }
    return db::TransactionAction::Reinstall;
}

std::vector<std::string> payload_paths(const InspectedPackage& package) {
    std::vector<std::string> paths;
    for (const package::ManifestEntry& entry : package.manifest) {
        if (entry.type != package::EntryType::Directory) {
            paths.push_back(entry.path);
        }
    }
    return paths;
}

/// The hash the installed version had for a backup path (D113).
std::optional<core::Sha256Digest> installed_hash(const db::PackageRecord& installed,
                                                 const std::string& path) {
    const auto backup = std::ranges::find(installed.backups, path, &db::BackupRecord::path);
    if (backup != installed.backups.end()) {
        return backup->sha256;
    }
    const auto file = std::ranges::find(installed.files, path, &db::FileRecord::path);
    return file == installed.files.end() ? std::nullopt : file->sha256;
}

} // namespace

// --- planning (steps 1 to 5) -------------------------------------------------

core::Expected<InstallTransaction> InstallTransaction::plan(InstallOptions options) {
    if (options.machine.empty()) {
        options.machine = host_architecture();
    }
    auto session = TransactionSession::open(options.root);
    if (!session) {
        return std::unexpected(session.error());
    }
    InstallTransaction transaction(std::move(options), std::move(*session));
    for (auto step : {&InstallTransaction::inspect_packages, &InstallTransaction::decide,
                      &InstallTransaction::check}) {
        if (auto done = (transaction.*step)(); !done) {
            return std::unexpected(done.error());
        }
    }
    return transaction;
}

InstallTransaction::InstallTransaction(InstallOptions options, TransactionSession session)
    : options_(std::move(options)), session_(std::move(session)),
      warnings_(session_.take_warnings()) {}

core::Expected<void> InstallTransaction::inspect_packages() {
    std::vector<InspectedPackage> inspected;
    PathSet names;
    for (const std::filesystem::path& file : options_.files) {
        auto package = inspect_package(file, options_.machine);
        if (!package) {
            return std::unexpected(package.error());
        }
        if (!names.insert(package->info.pkgname).second) {
            return error(core::ErrorCode::TransactionDuplicatePackage, {package->info.pkgname});
        }
        inspected.push_back(std::move(*package));
    }

    std::vector<OrderNode> nodes;
    nodes.reserve(inspected.size());
    for (const InspectedPackage& package : inspected) {
        nodes.push_back(
            {.names = names_of(package.info), .dependencies = dependency_names_of(package.info)});
    }
    for (const std::size_t index : dependency_order(nodes)) {
        packages_.push_back(std::move(inspected[index]));
    }
    return {};
}

core::Expected<void> InstallTransaction::decide() {
    db::PackageStore store(session_.database());
    for (const InspectedPackage& package : packages_) {
        const package::PackageInfo& info = package.info;
        auto installed = store.find(info.pkgname);
        if (!installed) {
            return std::unexpected(installed.error());
        }
        db::TransactionItem item{.action = db::TransactionAction::Install,
                                 .name = info.pkgname,
                                 .old_version = std::nullopt,
                                 .new_version = info.version.to_string(),
                                 .old_reason = std::nullopt,
                                 .new_reason = std::nullopt};
        Decision decision{.installed = std::move(*installed),
                          .reason = options_.reason.value_or(db::InstallReason::Explicit)};

        if (const auto& old = decision.installed) {
            auto reason = compare_with_installed(info, *old, item);
            if (!reason) {
                return std::unexpected(reason.error());
            }
            decision.reason = *reason;
        }
        decisions_.push_back(std::move(decision));
        items_.push_back(std::move(item));
    }
    return {};
}

core::Expected<db::InstallReason>
InstallTransaction::compare_with_installed(const package::PackageInfo& info,
                                           const db::PackageRecord& installed,
                                           db::TransactionItem& item) const {
    const std::string old_text = version_text_of(installed);
    auto old_version = version_from_text(old_text);
    if (!old_version) {
        return std::unexpected(old_version.error());
    }
    const auto order = version::compare(info.version, *old_version);
    if (order == std::weak_ordering::equivalent && !options_.reinstall) {
        return error(core::ErrorCode::PackageAlreadyInstalled, {info.pkgname, old_text});
    }
    if (order == std::weak_ordering::less && !options_.downgrade) {
        return error(core::ErrorCode::PackageOlderThanInstalled,
                     {info.pkgname, old_text, info.version.to_string()});
    }
    item.action = action_for(order);
    item.old_version = old_text;
    const db::InstallReason reason = options_.reason.value_or(installed.reason);
    if (reason != installed.reason) {
        item.old_reason = installed.reason;
        item.new_reason = reason;
    }
    return reason;
}

core::Expected<void> InstallTransaction::check() {
    if (auto relations = check_relations(); !relations) {
        return relations;
    }
    if (auto files = check_files_and_owners(); !files) {
        return files;
    }
    // An invalid hook that is already installed stops the transaction (D56).
    auto loaded = hooks::load_hooks(
        {.root = options_.root, .trusted_owner = options_.hook_owner, .invalid_is_error = true});
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    hooks_before_ = std::move(loaded->hooks);
    append(warnings_, std::move(loaded->warnings));
    return {};
}

core::Expected<void> InstallTransaction::check_relations() {
    db::PackageStore store(session_.database());
    std::vector<package::PackageInfo> arriving;
    std::vector<db::PackageRecord> leaving;
    PathSet leaving_names;
    for (std::size_t index = 0; index < packages_.size(); ++index) {
        arriving.push_back(packages_[index].info);
        if (const auto& installed = decisions_[index].installed) {
            leaving_names.insert(installed->name);
            leaving.push_back(*installed);
        }
    }
    DependencyView view(store, std::move(leaving_names), arriving);

    auto conflicts = check_conflicts(view, store, arriving);
    if (!conflicts) {
        return std::unexpected(conflicts.error());
    }
    add_problems(std::move(*conflicts));
    if (options_.break_deps) {
        return {}; // D38; conflicts still count (D108)
    }
    auto dependencies = check_new_dependencies(view, arriving);
    auto dependents = check_dependents(view, store, leaving);
    if (!dependencies || !dependents) {
        return std::unexpected(!dependencies ? dependencies.error() : dependents.error());
    }
    add_problems(std::move(*dependencies));
    add_problems(std::move(*dependents));
    return {};
}

core::Expected<void> InstallTransaction::check_files_and_owners() {
    db::PackageStore store(session_.database());
    // Interrupted transactions were marked failed when the session opened (D118).
    auto last = db::TransactionLog(session_.database()).last_status();
    if (!last) {
        return std::unexpected(last.error());
    }
    const LeftoverFiles leftovers = *last == db::TransactionStatus::Failed
                                        ? LeftoverFiles::Expected
                                        : LeftoverFiles::NotExpected;
    auto file_problems = check_file_conflicts(options_.root, store, packages_, leftovers);
    if (!file_problems) {
        return std::unexpected(file_problems.error());
    }
    add_problems(std::move(*file_problems));
    add_problems(check_privileged_directories(session_.root(), packages_, privileged_files()));

    auto declared = read_declared_accounts(packages_);
    auto account_files = accounts::AccountFiles::load(session_.root());
    if (!declared || !account_files) {
        return std::unexpected(!declared ? declared.error() : account_files.error());
    }
    add_problems(check_owners(packages_, *account_files, declared->entries));
    declared_accounts_ = std::move(declared->entries);
    append(warnings_, std::move(declared->warnings));
    return {};
}

void InstallTransaction::add_problems(std::vector<core::Error> found) {
    std::ranges::move(found, std::back_inserter(problems_));
}

std::vector<PrivilegedFile> InstallTransaction::privileged_files() const {
    return privileged_files_of(packages_);
}

const std::vector<db::TransactionItem>& InstallTransaction::items() const noexcept {
    return items_;
}

const std::vector<core::Error>& InstallTransaction::problems() const noexcept {
    return problems_;
}

const std::vector<core::Warning>& InstallTransaction::warnings() const noexcept {
    return warnings_;
}

// --- execution (steps 6 to 12) -----------------------------------------------

core::Expected<TransactionResult> InstallTransaction::execute() {
    if (executed_ || !problems_.empty()) {
        return error(core::ErrorCode::TransactionHasProblems, {});
    }
    executed_ = true;

    auto history = TransactionHistory::begin(
        session_.database(), {.text = options_.command, .break_deps = options_.break_deps}, items_);
    if (!history) {
        return std::unexpected(history.error());
    }
    if (auto applied = apply(*history); !applied) {
        [[maybe_unused]] const auto recorded = history->record_failed();
        return std::unexpected(applied.error());
    }
    if (auto finished = run_post_steps(*history); !finished) {
        // Committed already: the transaction is done, and its hooks stay pending (D30, D190).
        warnings_.emplace_back(core::WarningCode::PostTransactionIncomplete,
                               std::vector<std::string>{std::to_string(history->id())});
    }
    return TransactionResult{.transaction_id = history->id(), .warnings = std::move(warnings_)};
}

core::Expected<void> InstallTransaction::apply(TransactionHistory& history) {
    for (auto step : {&InstallTransaction::run_pre_steps, &InstallTransaction::extract,
                      &InstallTransaction::remove_old_versions}) {
        if (auto done = (this->*step)(); !done) {
            return done;
        }
    }
    return record(history);
}

core::Expected<void> InstallTransaction::run_pre_steps() {
    // Step 7: accounts.
    if (!declared_accounts_.empty()) {
        if (auto created = accounts::create_missing_accounts(session_.root(), declared_accounts_);
            !created) {
            return created;
        }
    }
    // Step 8: PreTransaction hooks, then pre_* functions.
    auto names = installed_package_names(session_.database());
    if (!names) {
        return std::unexpected(names.error());
    }
    const auto changes = package_changes();
    const auto fired = fired_hooks(hooks_before_, hooks::HookTiming::PreTransaction, changes);
    auto hook_warnings =
        run_pre_transaction_hooks(fired, {.root = options_.root,
                                          .installed_packages = *names,
                                          .started = hook_listener(options_.events)});
    if (!hook_warnings) {
        return std::unexpected(hook_warnings.error());
    }
    append(warnings_, std::move(*hook_warnings));

    for (std::size_t index = 0; index < packages_.size(); ++index) {
        const InspectedPackage& package = packages_[index];
        if (!package.install_script) {
            continue;
        }
        const ScriptStep step = script_step("pre", items_[index]);
        auto ran = run_install_script(options_.root, {.script = *package.install_script,
                                                      .function = step.function,
                                                      .arguments = step.arguments});
        if (!ran) {
            return error(core::ErrorCode::InstallScriptFailed,
                         {package.info.pkgname, step.function});
        }
        if (*ran == InstallScriptOutcome::SkippedNoShell) {
            warnings_.emplace_back(core::WarningCode::InstallScriptSkipped,
                                   std::vector<std::string>{package.info.pkgname});
        }
    }
    return {};
}

core::Expected<void> InstallTransaction::extract() {
    // Step 9, first phase: everything to .kpb-tmp (D111).
    // Read again: step 7 may have added accounts.
    auto accounts = accounts::AccountFiles::load(session_.root());
    if (!accounts) {
        return std::unexpected(accounts.error());
    }
    StagedChanges staged(session_.root());
    for (std::size_t index = 0; index < packages_.size(); ++index) {
        const InspectedPackage& package = packages_[index];
        auto file = reopen_package(package);
        if (!file) {
            return std::unexpected(file.error());
        }

        std::map<std::string, BackupAction, std::less<>> actions;
        for (const package::ManifestEntry& entry : package.manifest) {
            if (!entry.sha256 || !std::ranges::contains(package.info.backups, entry.path)) {
                continue;
            }
            auto on_disk = hash_of_regular_file(session_.root(), entry.path);
            if (!on_disk) {
                return std::unexpected(on_disk.error());
            }
            const auto& installed = decisions_[index].installed;
            actions.emplace(
                entry.path,
                decide_backup(
                    {.on_disk = *on_disk,
                     .installed = installed ? installed_hash(*installed, entry.path) : std::nullopt,
                     .incoming = *entry.sha256}));
        }

        PackageStager stager({.package = package.info.pkgname,
                              .root = session_.root(),
                              .accounts = *accounts,
                              .backup_actions = std::move(actions)},
                             staged);
        if (auto read = file->read_payload(stager); !read) {
            return std::unexpected(read.error()); // `staged` cleans up
        }
        append(warnings_, stager.take_warnings());
    }
    // Second phase: the renames.
    return staged.commit();
}

core::Expected<void> InstallTransaction::remove_old_versions() {
    // Every file or symlink of the transaction stays, whoever had it before (D109).
    PathSet arriving_paths;
    PathSet arriving_directories;
    for (const InspectedPackage& package : packages_) {
        for (const package::ManifestEntry& entry : package.manifest) {
            (entry.type == package::EntryType::Directory ? arriving_directories : arriving_paths)
                .insert(entry.path);
        }
    }

    db::PackageStore store(session_.database());
    for (const Decision& decision : decisions_) {
        if (!decision.installed) {
            continue;
        }
        const db::PackageRecord& old = *decision.installed;
        // A file that cannot be removed only warns: the new version is already in
        // place, and the database must say so (D190).
        append(warnings_,
               remove_files(session_.root(),
                            {.files = old.files, .backups = old.backups, .keep = arriving_paths}));

        std::vector<std::string> unused;
        for (const db::DirectoryRecord& directory : old.directories) {
            if (arriving_directories.contains(directory.path)) {
                continue;
            }
            auto owners = store.owners_of(directory.path);
            if (!owners) {
                return std::unexpected(owners.error());
            }
            if (std::ranges::all_of(*owners,
                                    [&](const std::string& owner) { return owner == old.name; })) {
                unused.push_back(directory.path);
            }
        }
        remove_empty_directories(session_.root(), std::move(unused));
    }
    return {};
}

core::Expected<void> InstallTransaction::record(TransactionHistory& history) {
    // Hooks are read again, so that those installed now already run (docs/spec/hooks.md).
    auto loaded = hooks::load_hooks(
        {.root = options_.root, .trusted_owner = options_.hook_owner, .invalid_is_error = false});
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    append(warnings_, std::move(loaded->warnings));
    hooks_after_ =
        fired_hooks(loaded->hooks, hooks::HookTiming::PostTransaction, package_changes());

    if (auto synced = sync_root(options_.root); !synced) {
        return synced;
    }

    // Step 11: one SQL transaction for every package and the done status.
    db::PackageStore store(session_.database());
    auto accounts = accounts::AccountFiles::load(session_.root());
    if (!accounts) {
        return std::unexpected(accounts.error());
    }
    auto sql = db::SqlTransaction::begin(session_.database());
    if (!sql) {
        return std::unexpected(sql.error());
    }
    for (std::size_t index = 0; index < packages_.size(); ++index) {
        const Decision& decision = decisions_[index];
        auto package_record = build_package_record(
            packages_[index], *accounts,
            {.reason = decision.reason, .install_date = TransactionSession::now()});
        if (!package_record) {
            return std::unexpected(package_record.error());
        }
        auto saved =
            decision.installed ? store.replace(*package_record) : store.insert(*package_record);
        if (!saved) {
            return saved;
        }
    }
    if (auto done = history.record_done(hook_names(hooks_after_)); !done) {
        return done;
    }
    if (auto committed = sql->commit(); !committed) {
        return committed;
    }
    if (auto warning = checkpoint_after_commit(session_.database())) {
        warnings_.push_back(std::move(*warning));
    }
    return {};
}

core::Expected<void> InstallTransaction::run_post_steps(TransactionHistory& history) {
    // Step 12: post_* functions, then PostTransaction hooks. Failures are warnings (D17).
    for (std::size_t index = 0; index < packages_.size(); ++index) {
        const InspectedPackage& package = packages_[index];
        if (!package.install_script) {
            continue;
        }
        const ScriptStep step = script_step("post", items_[index]);
        auto ran = run_install_script(options_.root, {.script = *package.install_script,
                                                      .function = step.function,
                                                      .arguments = step.arguments});
        if (!ran) {
            warnings_.emplace_back(core::WarningCode::InstallScriptFailed,
                                   std::vector<std::string>{package.info.pkgname, step.function});
        } else if (*ran == InstallScriptOutcome::SkippedNoShell) {
            warnings_.emplace_back(core::WarningCode::InstallScriptSkipped,
                                   std::vector<std::string>{package.info.pkgname});
        }
    }

    auto names = installed_package_names(session_.database());
    if (!names) {
        return std::unexpected(names.error());
    }
    auto hook_warnings =
        run_post_transaction_hooks(hooks_after_,
                                   {.root = options_.root,
                                    .installed_packages = *names,
                                    .started = hook_listener(options_.events)},
                                   {.log = history.log(), .transaction_id = history.id()});
    if (!hook_warnings) {
        return std::unexpected(hook_warnings.error());
    }
    append(warnings_, std::move(*hook_warnings));
    return {};
}

std::vector<hooks::PackageChange> InstallTransaction::package_changes() const {
    std::vector<hooks::PackageChange> changes;
    for (std::size_t index = 0; index < packages_.size(); ++index) {
        hooks::PackageChange change;
        change.package = packages_[index].info.pkgname;
        change.paths = payload_paths(packages_[index]);
        change.operation = hooks::HookOperation::Install;
        if (const auto& installed = decisions_[index].installed) {
            // Upgrade, reinstall and downgrade touch both versions (D56, D114).
            change.operation = hooks::HookOperation::Upgrade;
            for (const db::FileRecord& file : installed->files) {
                change.paths.push_back(file.path);
            }
        }
        changes.push_back(std::move(change));
    }
    return changes;
}

} // namespace kpb::transaction
