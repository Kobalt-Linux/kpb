// SPDX-License-Identifier: GPL-3.0-or-later
#include <span>
#include <string>
#include <vector>

#include "application.hpp"

int main(int argc, char** argv) {
    const std::span<char*> raw(argv, static_cast<std::size_t>(argc));
    const std::vector<std::string> arguments(raw.begin(), raw.end());
    return kpb::cli::run_application(arguments);
}
