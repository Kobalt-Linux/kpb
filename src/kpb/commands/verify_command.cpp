// SPDX-License-Identifier: GPL-3.0-or-later
#include "commands/verify_command.hpp"

#include <algorithm>
#include <format>
#include <string>

#include "i18n/translation.hpp"
#include "i18n/warning_messages.hpp"
#include "terminal.hpp"
#include "verify/package_verification.hpp"

namespace kpb::cli {

ExitStatus run_verify(const Invocation& invocation) {
    const auto report =
        verify::verify_packages({.root = invocation.global.root, .names = invocation.arguments});
    if (!report) {
        print_error(report.error());
        return exit_status_for(report.error());
    }
    // Divergences and notes are the result (D167); what could not be checked
    // is a warning (D165).
    std::size_t divergences = 0;
    for (const verify::Finding& finding : report->findings) {
        const std::string line =
            std::format("{}: {}", finding.package, i18n::describe(finding.detail));
        switch (finding.kind) {
        case verify::FindingKind::Divergence:
            ++divergences;
            print_result(line);
            break;
        case verify::FindingKind::Note:
            print_result(line);
            break;
        case verify::FindingKind::Unverified:
            print_message(i18n::tr("warning: ") + line);
            break;
        }
    }
    const std::string packages =
        i18n::fill(i18n::tr_plural("{0} package", "{0} packages", report->packages),
                   {{std::to_string(report->packages)}});
    const std::string paths = i18n::fill(i18n::tr_plural("{0} path", "{0} paths", report->paths),
                                         {{std::to_string(report->paths)}});
    const std::string differences =
        i18n::fill(i18n::tr_plural("{0} difference", "{0} differences", divergences),
                   {{std::to_string(divergences)}});
    // TRANSLATORS: {0} is "N packages", {1} "N paths" and {2} "N differences".
    const std::string summary = i18n::tr("{0} and {1} checked, {2}");
    print_message(i18n::fill(summary, {{packages, paths, differences}}));
    return divergences == 0 ? ExitStatus::Success : ExitStatus::Failure;
}

} // namespace kpb::cli
