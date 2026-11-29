// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <optional>
#include <string>

namespace kpb::db {

/// An installed package that answers to a name, either because it has that name
/// or because it provides it (docs/spec/versoes.md, "Satisfação").
struct Provider {
    std::string package_name;

    /// True when the package has the name itself, false when it provides it.
    bool is_the_package_itself = false;

    /// The version to compare against a constraint: the package's full version
    /// ("[epoch:]pkgver-pkgrel") when it is the package itself, or the version
    /// of the provides entry, which may be absent ("sh" rather than "sh=5.2").
    std::optional<std::string> version;
};

} // namespace kpb::db
