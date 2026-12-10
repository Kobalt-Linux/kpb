// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <filesystem>

#include "fs/root_directory.hpp"
#include "temporary_directory.hpp"

namespace kpb::tests {

/// A temporary root with an empty etc directory, and the root held open, for
/// the code that reads <root>/etc (D181).
class TestEtc {
public:
    TestEtc();

    /// <root>/etc
    [[nodiscard]] std::filesystem::path path() const;
    [[nodiscard]] const fs::RootDirectory& root() const noexcept;

private:
    TemporaryDirectory directory_;
    fs::RootDirectory root_;
};

} // namespace kpb::tests
