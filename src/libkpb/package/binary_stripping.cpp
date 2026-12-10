// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/binary_stripping.hpp"

#include <array>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "package/elf_reader.hpp"
#include "process/process_runner.hpp"
#include "process/system_environment.hpp"

namespace kpb::package {

namespace {

constexpr std::string_view strip_program = "/usr/bin/strip";

constexpr std::string_view ar_magic = "!<arch>\n";

bool is_ar_archive(const std::filesystem::path& file) {
    std::array<char, ar_magic.size()> header{};
    std::ifstream stream(file, std::ios::binary);
    stream.read(header.data(), header.size());
    return stream && std::string_view(header.data(), header.size()) == ar_magic;
}

/// The strip option for a file, or nothing if it is not a binary to strip.
core::Expected<std::optional<std::string_view>>
strip_option_for(const std::filesystem::path& file) {
    const auto elf = read_elf_info(file);
    if (!elf) {
        return std::unexpected(elf.error());
    }
    if (*elf) {
        switch ((*elf)->kind) {
        case ElfKind::Executable:
            return "--strip-all";
        case ElfKind::SharedLibrary:
            return "--strip-unneeded";
        case ElfKind::Other:
            return std::nullopt;
        }
    }
    if (is_ar_archive(file)) {
        return "--strip-debug";
    }
    return std::nullopt;
}

} // namespace

core::Expected<void> strip_binaries(const std::filesystem::path& root) {
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (auto iterator = std::filesystem::recursive_directory_iterator(root, error);
         !error && iterator != std::filesystem::recursive_directory_iterator();
         iterator.increment(error)) {
        if (!iterator->is_symlink() && iterator->is_regular_file(error)) {
            files.push_back(iterator->path());
        }
    }
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::FileReadFailed,
                                           {root.string(), std::to_string(error.value())}));
    }

    const std::vector<std::string> environment = process::system_environment();
    for (const auto& file : files) {
        const auto option = strip_option_for(file);
        if (!option) {
            return std::unexpected(option.error());
        }
        if (!*option) {
            continue;
        }
        // A fixed program and a clean environment, as for the phases: the result
        // must not depend on who runs the build (D188).
        const std::array<std::string, 3> command = {std::string(strip_program),
                                                    std::string(**option), file.string()};
        if (auto stripped = process::run_process({.arguments = command,
                                                  .root = std::nullopt,
                                                  .working_directory = "/",
                                                  .environment = environment,
                                                  .standard_input = std::nullopt,
                                                  .detached = true,
                                                  .output_copy = std::nullopt});
            !stripped) {
            return stripped;
        }
    }
    return {};
}

} // namespace kpb::package
