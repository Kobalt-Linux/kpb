// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <memory>
#include <span>

#include "core/expected.hpp"
#include "core/sha256_digest.hpp"

struct evp_md_ctx_st;

namespace kpb::crypto {

/// Computes a SHA-256 hash incrementally, with OpenSSL libcrypto (D21). This is
/// the only code that touches the OpenSSL API (D61). Move-only.
class Sha256Hasher {
public:
    [[nodiscard]] static core::Expected<Sha256Hasher> create();

    [[nodiscard]] core::Expected<void> update(std::span<const std::uint8_t> bytes);

    /// The hash of everything given to update(). The hasher cannot be used afterwards.
    [[nodiscard]] core::Expected<core::Sha256Digest> finish();

private:
    struct ContextFreer {
        void operator()(evp_md_ctx_st* context) const noexcept;
    };

    explicit Sha256Hasher(std::unique_ptr<evp_md_ctx_st, ContextFreer> context) noexcept;

    std::unique_ptr<evp_md_ctx_st, ContextFreer> context_;
};

/// The SHA-256 hash of a block of bytes held in memory.
[[nodiscard]] core::Expected<core::Sha256Digest> sha256_of(std::span<const std::uint8_t> bytes);

} // namespace kpb::crypto
