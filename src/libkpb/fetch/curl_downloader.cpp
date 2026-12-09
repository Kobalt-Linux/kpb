// SPDX-License-Identifier: GPL-3.0-or-later
#include "fetch/curl_downloader.hpp"

#include <array>
#include <cerrno>
#include <memory>
#include <string>
#include <system_error>

#include <curl/curl.h>
#include <fcntl.h>
#include <unistd.h>

#include "fs/file_descriptor.hpp"

namespace kpb::fetch {

namespace {

constexpr const char* allowed_protocols = "https,http,ftp"; // D125, D138
constexpr long max_redirects = 10;
constexpr long connect_timeout_seconds = 30;
constexpr long low_speed_bytes = 1;
constexpr long low_speed_seconds = 60;
constexpr const char* user_agent = "kpb/" KPB_VERSION;

struct EasyCleanup {
    void operator()(CURL* handle) const noexcept { curl_easy_cleanup(handle); }
};

using EasyHandle = std::unique_ptr<CURL, EasyCleanup>;

/// libcurl wants one global initialization before any handle; KPB runs a
/// single thread, so doing it on first use is enough.
bool initialize_curl() {
    static const bool initialized = curl_global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK;
    return initialized;
}

std::unexpected<core::Error> download_failed(const std::string& url, std::string reason) {
    return std::unexpected(
        core::Error(core::ErrorCode::SourceDownloadFailed, {url, std::move(reason)}));
}

/// libcurl's write callback: everything goes to the file descriptor in `user`.
std::size_t write_data(char* data, std::size_t size, std::size_t count, void* user) {
    const int descriptor = *static_cast<int*>(user);
    const std::size_t total = size * count;
    std::size_t written = 0;
    while (written < total) {
        const ssize_t result = ::write(descriptor, data + written, total - written);
        if (result < 0 && errno == EINTR) {
            continue;
        }
        if (result <= 0) {
            return 0; // libcurl stops with CURLE_WRITE_ERROR
        }
        written += static_cast<std::size_t>(result);
    }
    return total;
}

void configure(CURL* handle, const std::string& url, int* descriptor, char* error_buffer) {
    curl_easy_setopt(handle, CURLOPT_URL, url.c_str());
    curl_easy_setopt(handle, CURLOPT_PROTOCOLS_STR, allowed_protocols);
    curl_easy_setopt(handle, CURLOPT_REDIR_PROTOCOLS_STR, allowed_protocols);
    curl_easy_setopt(handle, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(handle, CURLOPT_MAXREDIRS, max_redirects);
    curl_easy_setopt(handle, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(handle, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(handle, CURLOPT_CONNECTTIMEOUT, connect_timeout_seconds);
    curl_easy_setopt(handle, CURLOPT_LOW_SPEED_LIMIT, low_speed_bytes);
    curl_easy_setopt(handle, CURLOPT_LOW_SPEED_TIME, low_speed_seconds);
    curl_easy_setopt(handle, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(handle, CURLOPT_USERAGENT, user_agent);
    curl_easy_setopt(handle, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(handle, CURLOPT_NOPROGRESS, 1L);
    curl_easy_setopt(handle, CURLOPT_WRITEFUNCTION, write_data);
    curl_easy_setopt(handle, CURLOPT_WRITEDATA, descriptor);
    curl_easy_setopt(handle, CURLOPT_ERRORBUFFER, error_buffer);
}

core::Expected<void> download(const std::string& url, const std::filesystem::path& destination) {
    if (!initialize_curl()) {
        return download_failed(url, "curl_global_init");
    }
    const EasyHandle handle(curl_easy_init());
    if (!handle) {
        return download_failed(url, "curl_easy_init");
    }
    fs::FileDescriptor file(::open(destination.c_str(),
                                   O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0644));
    if (!file.is_open()) {
        return std::unexpected(core::Error(core::ErrorCode::FileOpenFailed,
                                           {destination.string(), std::to_string(errno)}));
    }

    int descriptor = file.get();
    std::array<char, CURL_ERROR_SIZE> error_buffer{};
    configure(handle.get(), url, &descriptor, error_buffer.data());
    const CURLcode result = curl_easy_perform(handle.get());
    file = fs::FileDescriptor();
    if (result == CURLE_OK) {
        return {};
    }

    std::error_code ignored;
    std::filesystem::remove(destination, ignored);
    const std::string reason =
        error_buffer.front() != '\0' ? error_buffer.data() : curl_easy_strerror(result);
    return download_failed(url, reason);
}

} // namespace

Downloader curl_downloader() {
    return download;
}

} // namespace kpb::fetch
