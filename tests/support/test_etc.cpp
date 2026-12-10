// SPDX-License-Identifier: GPL-3.0-or-later
#include "test_etc.hpp"

namespace kpb::tests {

namespace {

fs::RootDirectory open_with_etc(const std::filesystem::path& root) {
    std::filesystem::create_directory(root / "etc");
    return fs::RootDirectory::open(root).value();
}

} // namespace

TestEtc::TestEtc() : root_(open_with_etc(directory_.path())) {}

std::filesystem::path TestEtc::path() const {
    return directory_.path() / "etc";
}

const fs::RootDirectory& TestEtc::root() const noexcept {
    return root_;
}

} // namespace kpb::tests
