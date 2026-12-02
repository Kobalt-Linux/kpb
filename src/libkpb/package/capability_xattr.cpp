// SPDX-License-Identifier: GPL-3.0-or-later
#include "package/capability_xattr.hpp"

#include <array>
#include <memory>
#include <string>

#include <linux/capability.h>
#include <sys/capability.h>

namespace kpb::package {

namespace {

struct CapabilitiesFreer {
    void operator()(_cap_struct* capabilities) const noexcept { cap_free(capabilities); }
};

std::unexpected<core::Error> invalid(std::string_view text) {
    return std::unexpected(core::Error(core::ErrorCode::InvalidCapabilities, {std::string(text)}));
}

bool has_flag(cap_t capabilities, cap_value_t capability, cap_flag_t flag) {
    cap_flag_value_t value = CAP_CLEAR;
    return cap_get_flag(capabilities, capability, flag, &value) == 0 && value == CAP_SET;
}

void append_little_endian(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (unsigned int shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFFU));
    }
}

} // namespace

core::Expected<std::vector<std::uint8_t>> capability_xattr_from_text(std::string_view text) {
    const std::string null_terminated(text);
    const std::unique_ptr<_cap_struct, CapabilitiesFreer> capabilities(
        cap_from_text(null_terminated.c_str()));
    if (!capabilities) {
        return invalid(text);
    }

    // Revision 2 stores 64 capability bits as two 32-bit words for each set.
    std::array<std::uint32_t, VFS_CAP_U32_2> permitted{};
    std::array<std::uint32_t, VFS_CAP_U32_2> inheritable{};
    bool effective = false;

    const int last = static_cast<int>(cap_max_bits()) - 1;
    for (int capability = 0; capability <= last; ++capability) {
        const auto value = static_cast<cap_value_t>(capability);
        const auto word = static_cast<std::size_t>(capability / 32);
        const std::uint32_t bit = 1U << static_cast<unsigned int>(capability % 32);
        if (has_flag(capabilities.get(), value, CAP_PERMITTED)) {
            permitted.at(word) |= bit;
        }
        if (has_flag(capabilities.get(), value, CAP_INHERITABLE)) {
            inheritable.at(word) |= bit;
        }
        // For files, "effective" is a single switch rather than a set.
        effective = effective || has_flag(capabilities.get(), value, CAP_EFFECTIVE);
    }

    std::vector<std::uint8_t> bytes;
    append_little_endian(bytes, VFS_CAP_REVISION_2 | (effective ? VFS_CAP_FLAGS_EFFECTIVE : 0U));
    for (std::size_t word = 0; word < VFS_CAP_U32_2; ++word) {
        append_little_endian(bytes, permitted.at(word));
        append_little_endian(bytes, inheritable.at(word));
    }
    return bytes;
}

} // namespace kpb::package
