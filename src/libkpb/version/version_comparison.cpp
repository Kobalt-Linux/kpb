// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/version_comparison.hpp"

#include "version/pkgver_comparison.hpp"

namespace kpb::version {

std::weak_ordering compare(const Version& left, const Version& right) {
    if (const auto order = left.epoch() <=> right.epoch(); std::is_neq(order)) {
        return order;
    }
    if (const auto order = compare_pkgver(left.pkgver(), right.pkgver()); std::is_neq(order)) {
        return order;
    }

    const auto left_pkgrel = left.pkgrel();
    const auto right_pkgrel = right.pkgrel();
    if (!left_pkgrel || !right_pkgrel) {
        return std::weak_ordering::equivalent;
    }
    return *left_pkgrel <=> *right_pkgrel;
}

} // namespace kpb::version
