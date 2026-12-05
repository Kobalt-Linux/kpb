// SPDX-License-Identifier: GPL-3.0-or-later
#include "fetch/file_checksum.hpp"

#include <array>

#include "crypto/sha256_hasher.hpp"
#include "fs/file_reader.hpp"

namespace kpb::fetch {

core::Expected<core::Sha256Digest> sha256_of_file(const std::filesystem::path& file) {
    auto reader = fs::FileReader::open(file);
    if (!reader) {
        return std::unexpected(reader.error());
    }
    auto hasher = crypto::Sha256Hasher::create();
    if (!hasher) {
        return std::unexpected(hasher.error());
    }
    std::array<std::uint8_t, 65536> buffer{};
    while (true) {
        auto count = reader->read(buffer);
        if (!count) {
            return std::unexpected(count.error());
        }
        if (*count == 0) {
            return hasher->finish();
        }
        if (auto updated = hasher->update(std::span(buffer).first(*count)); !updated) {
            return std::unexpected(updated.error());
        }
    }
}

} // namespace kpb::fetch
