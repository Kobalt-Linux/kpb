// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/disk_hash.hpp"

#include <array>

#include <sys/stat.h>

#include "crypto/sha256_hasher.hpp"
#include "fs/file_reader.hpp"

namespace kpb::transaction {

core::Expected<std::optional<core::Sha256Digest>>
hash_of_regular_file(const std::filesystem::path& path) {
    struct stat status{};
    if (::lstat(path.c_str(), &status) != 0 || !S_ISREG(status.st_mode)) {
        return std::nullopt;
    }
    auto reader = fs::FileReader::open(path);
    auto hasher = crypto::Sha256Hasher::create();
    if (!reader || !hasher) {
        return std::unexpected(!reader ? reader.error() : hasher.error());
    }
    std::array<std::uint8_t, 65536> buffer{};
    while (true) {
        auto count = reader->read(buffer);
        if (!count) {
            return std::unexpected(count.error());
        }
        if (*count == 0) {
            break;
        }
        if (auto updated = hasher->update(std::span(buffer).first(*count)); !updated) {
            return std::unexpected(updated.error());
        }
    }
    auto digest = hasher->finish();
    if (!digest) {
        return std::unexpected(digest.error());
    }
    return *digest;
}

} // namespace kpb::transaction
