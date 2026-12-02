// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <span>

#include "core/expected.hpp"
#include "package/manifest_entry.hpp"

namespace kpb::package {

/// Receives the payload of a package, entry by entry, in .FILES order.
///
/// Every entry has already been checked against .FILES when it arrives. For a
/// file, end_file() is called only after its size and SHA-256 matched (D52):
/// until then the sink must treat the data as untrusted (for example, keep it in
/// a .kpb-tmp file). If reading fails, no further call is made and the caller is
/// responsible for cleaning up what the sink wrote.
class PayloadSink {
public:
    PayloadSink() = default;
    virtual ~PayloadSink() = default;
    PayloadSink(const PayloadSink&) = delete;
    PayloadSink& operator=(const PayloadSink&) = delete;
    PayloadSink(PayloadSink&&) = delete;
    PayloadSink& operator=(PayloadSink&&) = delete;

    [[nodiscard]] virtual core::Expected<void> add_directory(const ManifestEntry& entry) = 0;
    [[nodiscard]] virtual core::Expected<void> add_symlink(const ManifestEntry& entry) = 0;

    [[nodiscard]] virtual core::Expected<void> begin_file(const ManifestEntry& entry) = 0;
    [[nodiscard]] virtual core::Expected<void>
    write_file_data(std::span<const std::uint8_t> data) = 0;
    [[nodiscard]] virtual core::Expected<void> end_file(const ManifestEntry& entry) = 0;
};

} // namespace kpb::package
