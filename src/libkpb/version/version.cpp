// SPDX-License-Identifier: GPL-3.0-or-later
#include "version/version.hpp"

#include <utility>

#include "core/number_parsing.hpp"
#include "version/pkgver_rules.hpp"

namespace kpb::version {

namespace {

std::unexpected<core::Error> make_error(core::ErrorCode code, std::string_view text) {
    return std::unexpected(core::Error(code, {std::string(text)}));
}

/// Reads an epoch or pkgrel. Leading zeros are rejected so that each version has
/// a single spelling (D71): "01" is invalid, "0" is not.
std::optional<std::uint64_t> parse_version_number(std::string_view digits) noexcept {
    if (digits.size() > 1 && digits.front() == '0') {
        return std::nullopt;
    }
    return core::parse_decimal_uint64(digits);
}

} // namespace

core::Expected<Version> Version::parse(std::string_view text, PkgrelPolicy policy) {
    std::string_view remaining = text;

    // Epoch 0 is only ever implied: writing "0:" would be a second spelling (D73).
    std::uint64_t epoch = 0;
    if (const auto colon = remaining.find(':'); colon != std::string_view::npos) {
        const auto parsed_epoch = parse_version_number(remaining.substr(0, colon));
        if (!parsed_epoch || *parsed_epoch == 0) {
            return make_error(core::ErrorCode::InvalidEpoch, text);
        }
        epoch = *parsed_epoch;
        remaining.remove_prefix(colon + 1);
    }

    // pkgver cannot contain '-', so the last one starts the pkgrel.
    std::optional<std::uint64_t> pkgrel;
    if (const auto dash = remaining.rfind('-'); dash != std::string_view::npos) {
        const auto parsed_pkgrel = parse_version_number(remaining.substr(dash + 1));
        if (!parsed_pkgrel || *parsed_pkgrel == 0) {
            return make_error(core::ErrorCode::InvalidPkgrel, text);
        }
        pkgrel = parsed_pkgrel;
        remaining.remove_suffix(remaining.size() - dash);
    } else if (policy == PkgrelPolicy::Required) {
        return make_error(core::ErrorCode::MissingPkgrel, text);
    }

    if (!is_valid_pkgver(remaining)) {
        return make_error(core::ErrorCode::InvalidPkgver, text);
    }

    return Version(epoch, std::string(remaining), pkgrel);
}

Version::Version(std::uint64_t epoch, std::string pkgver, std::optional<std::uint64_t> pkgrel)
    : epoch_(epoch), pkgver_(std::move(pkgver)), pkgrel_(pkgrel) {}

std::uint64_t Version::epoch() const noexcept {
    return epoch_;
}

const std::string& Version::pkgver() const noexcept {
    return pkgver_;
}

std::optional<std::uint64_t> Version::pkgrel() const noexcept {
    return pkgrel_;
}

std::string Version::to_string() const {
    std::string text;
    if (epoch_ != 0) {
        text += std::to_string(epoch_);
        text += ':';
    }
    text += pkgver_;
    if (pkgrel_) {
        text += '-';
        text += std::to_string(*pkgrel_);
    }
    return text;
}

} // namespace kpb::version
