// SPDX-License-Identifier: GPL-3.0-or-later
#include "terminal.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

#include <unistd.h>

#include "display_text.hpp"
#include "i18n/error_messages.hpp"
#include "i18n/translation.hpp"
#include "i18n/warning_messages.hpp"

namespace kpb::cli {

void print_error(std::string_view text) {
    std::cerr << i18n::tr("error: ") << escape_controls(text, LineBreaks::Kept) << '\n';
}

void print_error(const core::Error& error) {
    print_error(i18n::describe(displayable(error)));
}

void print_warnings(std::span<const core::Warning> warnings) {
    for (const core::Warning& warning : warnings) {
        std::cerr << i18n::tr("warning: ") << i18n::describe(displayable(warning)) << '\n';
    }
}

void print_message(std::string_view text) {
    std::cerr << escape_controls(text, LineBreaks::Kept) << '\n';
}

void print_result(std::string_view text) {
    std::cout << escape_controls(text, LineBreaks::Kept) << '\n';
}

Confirmation confirm(const ConfirmationRequest& request) {
    if (request.assume_yes && !request.break_deps) {
        return Confirmation::Accepted;
    }
    if (::isatty(STDIN_FILENO) == 0) {
        return Confirmation::NeedsYes;
    }
    std::cerr << i18n::tr("Continue? [Y/n] ") << std::flush;
    std::string answer;
    if (!std::getline(std::cin, answer)) {
        std::cerr << '\n';
        return Confirmation::Declined;
    }
    // rpmatch(3) knows the yes and no answers of the user's language.
    return answer.empty() || ::rpmatch(answer.c_str()) == 1 ? Confirmation::Accepted
                                                            : Confirmation::Declined;
}

} // namespace kpb::cli
