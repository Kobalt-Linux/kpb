// SPDX-License-Identifier: GPL-3.0-or-later
#include "crypto/sha256_hasher.hpp"

#include <utility>

#include <openssl/evp.h>

namespace kpb::crypto {

namespace {

std::unexpected<core::Error> hash_failed() {
    return std::unexpected(core::Error(core::ErrorCode::HashFailed));
}

} // namespace

void Sha256Hasher::ContextFreer::operator()(evp_md_ctx_st* context) const noexcept {
    EVP_MD_CTX_free(context);
}

Sha256Hasher::Sha256Hasher(std::unique_ptr<evp_md_ctx_st, ContextFreer> context) noexcept
    : context_(std::move(context)) {}

core::Expected<Sha256Hasher> Sha256Hasher::create() {
    std::unique_ptr<evp_md_ctx_st, ContextFreer> context(EVP_MD_CTX_new());
    if (!context || EVP_DigestInit_ex(context.get(), EVP_sha256(), nullptr) != 1) {
        return hash_failed();
    }
    return Sha256Hasher(std::move(context));
}

core::Expected<void> Sha256Hasher::update(std::span<const std::uint8_t> bytes) {
    if (EVP_DigestUpdate(context_.get(), bytes.data(), bytes.size()) != 1) {
        return hash_failed();
    }
    return {};
}

core::Expected<core::Sha256Digest> Sha256Hasher::finish() {
    core::Sha256Digest digest{};
    unsigned int length = 0;
    if (EVP_DigestFinal_ex(context_.get(), digest.data(), &length) != 1 ||
        length != digest.size()) {
        return hash_failed();
    }
    return digest;
}

core::Expected<core::Sha256Digest> sha256_of(std::span<const std::uint8_t> bytes) {
    auto hasher = Sha256Hasher::create();
    if (!hasher) {
        return std::unexpected(hasher.error());
    }
    if (auto updated = hasher->update(bytes); !updated) {
        return std::unexpected(updated.error());
    }
    return hasher->finish();
}

} // namespace kpb::crypto
