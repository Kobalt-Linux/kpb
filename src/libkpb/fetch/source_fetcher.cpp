// SPDX-License-Identifier: GPL-3.0-or-later
#include "fetch/source_fetcher.hpp"

#include <cerrno>
#include <cstdlib>
#include <string>
#include <system_error>

#include <fcntl.h>
#include <unistd.h>

#include "core/hex.hpp"
#include "fetch/file_checksum.hpp"

namespace kpb::fetch {

namespace {

constexpr std::string_view partial_suffix = ".part";

/// Checks `file` against the hash `source` declares.
core::Expected<void> verify(const recipe::SourceEntry& source, const std::filesystem::path& file) {
    const auto digest = sha256_of_file(file);
    if (!digest) {
        return std::unexpected(digest.error());
    }
    if (*digest != source.sha256) {
        return std::unexpected(
            core::Error(core::ErrorCode::SourceHashMismatch, {source.name, file.string()}));
    }
    return {};
}

/// A name of the form "<name>.XXXXXX.part" that no other download uses (D195).
/// The file is created to reserve the name and removed again: the downloader
/// creates it with O_EXCL.
core::Expected<std::filesystem::path> unique_partial_name(const std::filesystem::path& cached) {
    std::string name = cached.string() + ".XXXXXX" + std::string(partial_suffix);
    const int descriptor =
        ::mkostemps(name.data(), static_cast<int>(partial_suffix.size()), O_CLOEXEC);
    if (descriptor < 0) {
        return std::unexpected(core::Error(core::ErrorCode::FileWriteFailed,
                                           {cached.string(), std::to_string(errno)}));
    }
    ::close(descriptor);
    ::unlink(name.c_str());
    return std::filesystem::path(name);
}

/// Downloads into a unique ".part" file and renames it once the hash matches,
/// so builds that fetch the same source at once never share a file.
core::Expected<void> download_into_cache(const recipe::SourceEntry& source, const std::string& url,
                                         const std::filesystem::path& cached,
                                         const Downloader& download) {
    auto reserved = unique_partial_name(cached);
    if (!reserved) {
        return std::unexpected(reserved.error());
    }
    const std::filesystem::path& partial = *reserved;
    std::error_code error;

    auto checked = download(url, partial).and_then([&] { return verify(source, partial); });
    if (!checked) {
        std::filesystem::remove(partial, error);
        return checked;
    }
    if (::rename(partial.c_str(), cached.c_str()) != 0) {
        return std::unexpected(core::Error(core::ErrorCode::FileRenameFailed,
                                           {cached.string(), std::to_string(errno)}));
    }
    return {};
}

core::Expected<std::filesystem::path> fetch_download(const recipe::SourceEntry& source,
                                                     const std::string& url,
                                                     const FetchRequest& request) {
    const std::filesystem::path directory =
        request.source_cache / core::to_lowercase_hex(source.sha256);
    std::filesystem::path cached = directory / source.name;

    std::error_code error;
    if (std::filesystem::exists(cached, error)) {
        auto valid = verify(source, cached);
        if (valid) {
            return cached;
        }
        if (valid.error().code() != core::ErrorCode::SourceHashMismatch) {
            return std::unexpected(valid.error());
        }
        // A damaged cache entry is downloaded again (D193).
        std::filesystem::remove(cached, error);
    }
    std::filesystem::create_directories(directory, error);
    if (error) {
        return std::unexpected(core::Error(core::ErrorCode::DirectoryCreationFailed,
                                           {directory.string(), std::to_string(error.value())}));
    }
    return download_into_cache(source, url, cached, request.download).transform([&] {
        return cached;
    });
}

core::Expected<std::filesystem::path> fetch_one(const recipe::SourceEntry& source,
                                                const FetchRequest& request) {
    if (source.url) {
        return fetch_download(source, *source.url, request);
    }
    std::filesystem::path local = request.recipe_directory / source.name;
    return verify(source, local).transform([&] { return local; });
}

} // namespace

core::Expected<std::vector<FetchedSource>> fetch_sources(const FetchRequest& request) {
    std::vector<FetchedSource> fetched;
    fetched.reserve(request.sources.size());
    for (const recipe::SourceEntry& source : request.sources) {
        auto file = fetch_one(source, request);
        if (!file) {
            return std::unexpected(file.error());
        }
        fetched.push_back(
            {.name = source.name, .file = std::move(*file), .extract = source.extract});
    }
    return fetched;
}

} // namespace kpb::fetch
