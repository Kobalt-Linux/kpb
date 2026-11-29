// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "core/expected.hpp"

namespace kpb::version {

/// Whether a version being parsed must end with "-pkgrel".
enum class PkgrelPolicy : std::uint8_t {
    Required, ///< A package version: "[epoch:]pkgver-pkgrel".
    Optional, ///< The version inside a constraint, where pkgrel may be omitted.
};

/// A version in the form "[epoch:]pkgver-pkgrel" (docs/spec/versoes.md).
///
/// The epoch defaults to 0, including in constraints (D55). The pkgrel is
/// absent only in versions parsed with PkgrelPolicy::Optional.
class Version {
public:
    [[nodiscard]] static core::Expected<Version> parse(std::string_view text, PkgrelPolicy policy);

    [[nodiscard]] std::uint64_t epoch() const noexcept;
    [[nodiscard]] const std::string& pkgver() const noexcept;
    [[nodiscard]] std::optional<std::uint64_t> pkgrel() const noexcept;

    /// Canonical text: the epoch appears only when it is not 0.
    [[nodiscard]] std::string to_string() const;

private:
    Version(std::uint64_t epoch, std::string pkgver, std::optional<std::uint64_t> pkgrel);

    std::uint64_t epoch_;
    std::string pkgver_;
    std::optional<std::uint64_t> pkgrel_;
};

} // namespace kpb::version
