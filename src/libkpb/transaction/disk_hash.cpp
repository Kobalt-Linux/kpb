// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/disk_hash.hpp"

#include <array>
#include <cerrno>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>

#include "crypto/sha256_hasher.hpp"
#include "fs/file_reader.hpp"

namespace kpb::transaction {

namespace {

/// The errors that mean "no regular file there".
bool means_absent(const std::error_code& error) {
    const int value = error.value();
    return value == ENOENT || value == ENOTDIR || value == ELOOP || value == ENXIO;
}

} // namespace

core::Expected<std::optional<core::Sha256Digest>>
hash_of_regular_file(const fs::RootDirectory& root, std::string_view relative) {
    // O_NONBLOCK: a FIFO in the place of the file must not block the open.
    auto opened =
        root.open_below(relative, O_RDONLY | O_NOFOLLOW | O_NONBLOCK, fs::Resolution::NoSymlinks);
    if (!opened) {
        if (means_absent(opened.error())) {
            return std::nullopt;
        }
        return std::unexpected(
            core::Error(core::ErrorCode::FileOpenFailed,
                        {root.shown(relative).string(), std::to_string(opened.error().value())}));
    }
    struct stat status{};
    if (::fstat(opened->get(), &status) != 0 || !S_ISREG(status.st_mode)) {
        return std::nullopt;
    }
    auto reader = fs::FileReader::adopt(root.shown(relative), std::move(*opened));
    auto hasher = crypto::Sha256Hasher::create();
    if (!hasher) {
        return std::unexpected(hasher.error());
    }
    std::array<std::uint8_t, 65536> buffer{};
    while (true) {
        auto count = reader.read(buffer);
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
