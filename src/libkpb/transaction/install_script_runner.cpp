// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/install_script_runner.hpp"

#include <cerrno>
#include <cstdlib>
#include <format>
#include <optional>
#include <system_error>
#include <vector>

#include <sys/stat.h>

#include "db/database_paths.hpp"
#include "fs/atomic_write.hpp"
#include "process/process_runner.hpp"
#include "process/system_environment.hpp"

namespace kpb::transaction {

namespace {

constexpr std::string_view shell = "/usr/bin/bash";

bool is_system_root(const std::filesystem::path& root) {
    return root.lexically_normal() == "/";
}

/// A directory only root can enter, removed with its contents on destruction.
class ScriptDirectory {
public:
    static core::Expected<ScriptDirectory> create(const std::filesystem::path& parent) {
        std::string pattern = (parent / "install.XXXXXX").string();
        if (::mkdtemp(pattern.data()) == nullptr) {
            const int error_number = errno;
            return std::unexpected(core::Error(core::ErrorCode::DirectoryCreationFailed,
                                               {pattern, std::to_string(error_number)}));
        }
        return ScriptDirectory(pattern);
    }

    ~ScriptDirectory() {
        if (!path_.empty()) {
            std::error_code ignored;
            std::filesystem::remove_all(path_, ignored);
        }
    }

    ScriptDirectory(const ScriptDirectory&) = delete;
    ScriptDirectory& operator=(const ScriptDirectory&) = delete;
    ScriptDirectory(ScriptDirectory&& other) noexcept : path_(std::move(other.path_)) {
        other.path_.clear();
    }
    ScriptDirectory& operator=(ScriptDirectory&&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }

private:
    explicit ScriptDirectory(std::filesystem::path path) : path_(std::move(path)) {}

    std::filesystem::path path_;
};

std::string source_and_call(std::string_view function) {
    // No redirection to /dev/null: a root being bootstrapped may not have /dev yet.
    return std::format(
        R"script(source "$0"; if [[ -n "$(declare -F {0})" ]]; then {0} "$@"; fi)script", function);
}

} // namespace

core::Expected<InstallScriptOutcome> run_install_script(const std::filesystem::path& root,
                                                        const InstallScriptCall& call) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(root / std::filesystem::path(shell).relative_path(),
                                          error)) {
        return InstallScriptOutcome::SkippedNoShell;
    }

    auto directory = ScriptDirectory::create(db::database_directory(root));
    if (!directory) {
        return std::unexpected(directory.error());
    }
    const std::filesystem::path script = directory->path() / ".INSTALL";
    if (auto written = fs::write_file_atomically(script, call.script, S_IRUSR | S_IWUSR);
        !written) {
        return std::unexpected(written.error());
    }

    // The script path as seen from inside the root.
    const std::filesystem::path inside =
        is_system_root(root) ? script : "/" / script.lexically_relative(root);
    std::vector<std::string> arguments = {std::string(shell), "-c", source_and_call(call.function),
                                          inside.string()};
    arguments.insert(arguments.end(), call.arguments.begin(), call.arguments.end());

    const std::vector<std::string> environment = process::system_environment();
    const process::ProcessOptions options{
        .arguments = arguments,
        .root = is_system_root(root) ? std::nullopt : std::optional<std::filesystem::path>(root),
        .working_directory = "/",
        .environment = environment,
        .standard_input = std::nullopt,
        .output_copy = std::nullopt};
    if (auto ran = process::run_process(options); !ran) {
        return std::unexpected(ran.error());
    }
    return InstallScriptOutcome::Ran;
}

} // namespace kpb::transaction
