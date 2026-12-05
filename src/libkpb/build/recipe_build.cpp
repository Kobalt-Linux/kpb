// SPDX-License-Identifier: GPL-3.0-or-later
#include "build/recipe_build.hpp"

#include <ctime>
#include <utility>

#include <unistd.h>

#include "build/build_directory.hpp"
#include "build/build_result_codec.hpp"
#include "build/build_steps.hpp"
#include "build/ownership_handover.hpp"
#include "build/package_delivery.hpp"
#include "build/recipe_copy.hpp"
#include "process/user_switch.hpp"
#include "version/name_rules.hpp"

namespace kpb::build {

namespace {

constexpr std::string_view default_label = "build";

/// Names the <builddir> after the recipe directory, usually the pkgname: the
/// recipe itself is only read later, without privileges (D48).
std::string label_for(const std::filesystem::path& recipe_directory) {
    const std::string name = std::filesystem::absolute(recipe_directory).lexically_normal()
                                 .filename()
                                 .string();
    return version::is_valid_package_name(name) ? name : std::string(default_label);
}

/// Who runs the unprivileged part: the build user when KPB is root (D14),
/// otherwise the caller itself, shown by an empty value.
using BuildIdentity = std::optional<process::UserIds>;

core::Expected<BuildIdentity> build_identity(const BuildSettings& settings) {
    if (::geteuid() != 0) {
        return BuildIdentity{};
    }
    const auto user = process::find_user(settings.build_user);
    if (!user) {
        return std::unexpected(
            core::Error(core::ErrorCode::BuildUserMissing, {settings.build_user}));
    }
    return user;
}

/// Copies the recipe and, as root, gives the <builddir> and SRCDEST to the build user.
core::Expected<void> prepare_directory(const BuildDirectory& directory,
                                       const BuildRequest& request,
                                       const BuildIdentity& identity) {
    auto prepared = copy_recipe(request.recipe_directory, directory.recipe());
    if (prepared && identity) {
        prepared = hand_over(directory.path(), *identity).and_then([&] {
            return prepare_source_cache(request.settings.source_cache, *identity);
        });
    }
    return prepared;
}

core::Expected<BuiltPackage> run_steps(const BuildDirectory& directory,
                                       const BuildRequest& request,
                                       const BuildIdentity& identity) {
    const BuildStepsRequest steps{.directory = directory,
                                  .settings = request.settings,
                                  .caller_environment = request.caller_environment,
                                  .download = request.download,
                                  .allow_check = request.run_check,
                                  .now = static_cast<std::int64_t>(std::time(nullptr))};
    if (!identity) {
        return run_build_steps(steps);
    }
    return process::run_as_user(*identity, [&] {
               return encode_build_result(run_build_steps(steps));
           }).and_then(decode_build_result);
}

core::Expected<BuildOutcome> build_and_deliver(const BuildDirectory& directory,
                                               const BuildRequest& request,
                                               const BuildIdentity& identity) {
    auto built = prepare_directory(directory, request, identity).and_then([&] {
        return run_steps(directory, request, identity);
    });
    if (!built) {
        return std::unexpected(built.error());
    }
    const std::filesystem::path log = directory.log_file();
    auto delivered = deliver_package({.package = built->file,
                                      .log = log,
                                      .destination = request.settings.package_destination});
    if (!delivered) {
        return std::unexpected(delivered.error());
    }
    return BuildOutcome{.package = std::move(delivered->package),
                        .log = std::move(delivered->log),
                        .warnings = std::move(built->warnings),
                        .kept_directory = std::nullopt};
}

/// As root, the build user empties the tree it owns, so root never walks a tree
/// that an unprivileged process could still be changing. Root then removes
/// the empty top directory, which the build user may not be allowed to unlink
/// from BUILDDIR; rmdir(2) follows no link and fails if anything is left.
void remove_directory(const BuildDirectory& directory, const BuildIdentity& identity) {
    if (!identity) {
        directory.remove();
        return;
    }
    [[maybe_unused]] const auto emptied = process::run_as_user(*identity, [&] {
        directory.remove();
        return std::string{};
    });
    ::rmdir(directory.path().c_str());
}

} // namespace

std::expected<BuildOutcome, BuildFailure> build_recipe(const BuildRequest& request) {
    const auto identity = build_identity(request.settings);
    if (!identity) {
        return std::unexpected(BuildFailure{.error = identity.error(), .kept_directory = {}});
    }
    auto directory = BuildDirectory::create(request.settings.build_root,
                                            label_for(request.recipe_directory));
    if (!directory) {
        return std::unexpected(BuildFailure{.error = directory.error(), .kept_directory = {}});
    }

    auto outcome = build_and_deliver(*directory, request, *identity);
    const bool keep = outcome ? request.keep_directory : !request.clean_on_failure;
    if (!keep) {
        remove_directory(*directory, *identity);
    }
    const std::optional<std::filesystem::path> kept =
        keep ? std::optional(directory->path()) : std::nullopt;

    if (!outcome) {
        return std::unexpected(BuildFailure{.error = outcome.error(), .kept_directory = kept});
    }
    outcome->kept_directory = kept;
    return std::move(*outcome);
}

} // namespace kpb::build
