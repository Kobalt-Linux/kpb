// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/remove_transaction.hpp"

#include <algorithm>
#include <ranges>
#include <set>
#include <string>
#include <utility>

#include "db/package_store.hpp"
#include "db/sql_transaction.hpp"
#include "hooks/hook_loader.hpp"
#include "transaction/database_checkpoint.hpp"
#include "transaction/dependency_check.hpp"
#include "transaction/dependency_view.hpp"
#include "transaction/file_removal.hpp"
#include "transaction/install_script_runner.hpp"
#include "transaction/package_order.hpp"
#include "transaction/relation_conversion.hpp"

namespace kpb::transaction {

namespace {

using NameSet = std::set<std::string, std::less<>>;

constexpr std::string_view pre_remove = "pre_remove";
constexpr std::string_view post_remove = "post_remove";

void append(std::vector<core::Warning>& to, std::vector<core::Warning> from) {
    std::ranges::move(from, std::back_inserter(to));
}

} // namespace

// --- planning ----------------------------------------------------------------

core::Expected<RemoveTransaction> RemoveTransaction::plan(RemoveOptions options) {
    auto session = TransactionSession::open(options.root);
    if (!session) {
        return std::unexpected(session.error());
    }
    RemoveTransaction transaction(std::move(options), std::move(*session));
    if (auto found = transaction.find_packages(); !found) {
        return std::unexpected(found.error());
    }
    if (auto checked = transaction.check(); !checked) {
        return std::unexpected(checked.error());
    }
    return transaction;
}

RemoveTransaction::RemoveTransaction(RemoveOptions options, TransactionSession session)
    : options_(std::move(options)), session_(std::move(session)),
      warnings_(session_.take_warnings()) {}

core::Expected<void> RemoveTransaction::find_packages() {
    db::PackageStore store(session_.database());
    std::vector<db::PackageRecord> found;
    NameSet seen;
    for (const std::string& name : options_.names) {
        if (!seen.insert(name).second) {
            return std::unexpected(
                core::Error(core::ErrorCode::TransactionDuplicatePackage, {name}));
        }
        auto record = store.find(name);
        if (!record) {
            return std::unexpected(record.error());
        }
        if (!*record) {
            return std::unexpected(core::Error(core::ErrorCode::PackageNotFound, {name}));
        }
        found.push_back(std::move(**record));
    }

    std::vector<OrderNode> nodes;
    nodes.reserve(found.size());
    for (const db::PackageRecord& package : found) {
        nodes.push_back({.names = names_of(package), .dependencies = dependency_names_of(package)});
    }
    // Dependents go first: the reverse of the installation order (D116).
    for (const std::size_t index : std::views::reverse(dependency_order(nodes))) {
        items_.push_back({.action = db::TransactionAction::Remove,
                          .name = found[index].name,
                          .old_version = version_text_of(found[index]),
                          .new_version = std::nullopt,
                          .old_reason = std::nullopt,
                          .new_reason = std::nullopt});
        packages_.push_back(std::move(found[index]));
    }
    return {};
}

core::Expected<void> RemoveTransaction::check() {
    if (!options_.break_deps) {
        db::PackageStore store(session_.database());
        NameSet leaving;
        for (const db::PackageRecord& package : packages_) {
            leaving.insert(package.name);
        }
        DependencyView view(store, std::move(leaving), {});
        auto dependents = check_dependents(view, store, packages_);
        if (!dependents) {
            return std::unexpected(dependents.error());
        }
        problems_ = std::move(*dependents);
    }
    auto loaded = hooks::load_hooks(
        {.root = options_.root, .trusted_owner = options_.hook_owner, .invalid_is_error = true});
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    hooks_before_ = std::move(loaded->hooks);
    append(warnings_, std::move(loaded->warnings));
    return {};
}

const std::vector<db::TransactionItem>& RemoveTransaction::items() const noexcept {
    return items_;
}

const std::vector<core::Error>& RemoveTransaction::problems() const noexcept {
    return problems_;
}

const std::vector<core::Warning>& RemoveTransaction::warnings() const noexcept {
    return warnings_;
}

// --- execution ---------------------------------------------------------------

core::Expected<TransactionResult> RemoveTransaction::execute() {
    if (executed_ || !problems_.empty()) {
        return std::unexpected(core::Error(core::ErrorCode::TransactionHasProblems));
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

core::Expected<void> RemoveTransaction::apply(TransactionHistory& history) {
    if (auto pre = run_pre_steps(); !pre) {
        return pre;
    }
    if (auto removed = remove_from_disk(); !removed) {
        return removed;
    }
    return record(history);
}

core::Expected<void> RemoveTransaction::run_pre_steps() {
    // Step 4: PreTransaction hooks, then pre_remove.
    auto names = installed_package_names(session_.database());
    if (!names) {
        return std::unexpected(names.error());
    }
    const auto fired =
        fired_hooks(hooks_before_, hooks::HookTiming::PreTransaction, package_changes());
    auto hook_warnings =
        run_pre_transaction_hooks(fired, {.root = options_.root,
                                          .installed_packages = *names,
                                          .started = hook_listener(options_.events)});
    if (!hook_warnings) {
        return std::unexpected(hook_warnings.error());
    }
    append(warnings_, std::move(*hook_warnings));

    for (std::size_t index = 0; index < packages_.size(); ++index) {
        const db::PackageRecord& package = packages_[index];
        if (!package.install_script) {
            continue;
        }
        const std::vector<std::string> arguments = {items_[index].old_version.value_or("")};
        auto ran = run_install_script(
            options_.root,
            {.script = *package.install_script, .function = pre_remove, .arguments = arguments});
        if (!ran) {
            return std::unexpected(core::Error(core::ErrorCode::InstallScriptFailed,
                                               {package.name, std::string(pre_remove)}));
        }
        if (*ran == InstallScriptOutcome::SkippedNoShell) {
            warnings_.emplace_back(core::WarningCode::InstallScriptSkipped,
                                   std::vector<std::string>{package.name});
        }
    }
    return {};
}

core::Expected<void> RemoveTransaction::remove_from_disk() {
    // Step 5: files and symlinks.
    const std::set<std::string, std::less<>> keep_nothing;
    NameSet leaving;
    for (const db::PackageRecord& package : packages_) {
        leaving.insert(package.name);
        append(warnings_, remove_files(session_.root(), {.files = package.files,
                                                         .backups = package.backups,
                                                         .keep = keep_nothing}));
    }

    // Step 6: directories no remaining package references.
    db::PackageStore store(session_.database());
    NameSet unused;
    for (const db::PackageRecord& package : packages_) {
        for (const db::DirectoryRecord& directory : package.directories) {
            auto owners = store.owners_of(directory.path);
            if (!owners) {
                return std::unexpected(owners.error());
            }
            if (std::ranges::all_of(
                    *owners, [&](const std::string& owner) { return leaving.contains(owner); })) {
                unused.insert(directory.path);
            }
        }
    }
    remove_empty_directories(session_.root(), {unused.begin(), unused.end()});
    return {};
}

core::Expected<void> RemoveTransaction::record(TransactionHistory& history) {
    // Hooks removed by this transaction are gone from disk and do not run.
    auto loaded = hooks::load_hooks(
        {.root = options_.root, .trusted_owner = options_.hook_owner, .invalid_is_error = false});
    if (!loaded) {
        return std::unexpected(loaded.error());
    }
    append(warnings_, std::move(loaded->warnings));
    hooks_after_ =
        fired_hooks(loaded->hooks, hooks::HookTiming::PostTransaction, package_changes());

    // Step 7: one SQL transaction.
    db::PackageStore store(session_.database());
    auto sql = db::SqlTransaction::begin(session_.database());
    if (!sql) {
        return std::unexpected(sql.error());
    }
    for (const db::PackageRecord& package : packages_) {
        if (auto removed = store.remove(package.name); !removed) {
            return removed;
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

core::Expected<void> RemoveTransaction::run_post_steps(TransactionHistory& history) {
    // Step 8: post_remove, then PostTransaction hooks. Failures are warnings (D17).
    for (std::size_t index = 0; index < packages_.size(); ++index) {
        const db::PackageRecord& package = packages_[index];
        if (!package.install_script) {
            continue;
        }
        const std::vector<std::string> arguments = {items_[index].old_version.value_or("")};
        auto ran = run_install_script(
            options_.root,
            {.script = *package.install_script, .function = post_remove, .arguments = arguments});
        if (!ran) {
            warnings_.emplace_back(
                core::WarningCode::InstallScriptFailed,
                std::vector<std::string>{package.name, std::string(post_remove)});
        } else if (*ran == InstallScriptOutcome::SkippedNoShell) {
            warnings_.emplace_back(core::WarningCode::InstallScriptSkipped,
                                   std::vector<std::string>{package.name});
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

std::vector<hooks::PackageChange> RemoveTransaction::package_changes() const {
    std::vector<hooks::PackageChange> changes;
    for (const db::PackageRecord& package : packages_) {
        hooks::PackageChange change;
        change.operation = hooks::HookOperation::Remove;
        change.package = package.name;
        for (const db::FileRecord& file : package.files) {
            change.paths.push_back(file.path);
        }
        changes.push_back(std::move(change));
    }
    return changes;
}

} // namespace kpb::transaction
