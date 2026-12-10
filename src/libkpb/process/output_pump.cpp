// SPDX-License-Identifier: GPL-3.0-or-later
#include "process/output_pump.hpp"

#include <array>
#include <cerrno>
#include <cstdint>
#include <span>
#include <string_view>

#include <poll.h>
#include <unistd.h>

namespace kpb::process {

namespace {

constexpr std::size_t chunk_size = 65536;

/// Writes all of `data`; gives up quietly on an error.
void copy_to(int descriptor, std::string_view data) noexcept {
    while (!data.empty()) {
        const ssize_t written = ::write(descriptor, data.data(), data.size());
        if (written < 0 && errno == EINTR) {
            continue;
        }
        if (written <= 0) {
            return;
        }
        data.remove_prefix(static_cast<std::size_t>(written));
    }
}

/// What one read gave: data, the end of the stream, or a failure.
enum class ReadResult : std::uint8_t { Data, End, Failed };

ReadResult read_chunk(int descriptor, std::span<char> buffer, std::string_view& data) noexcept {
    while (true) {
        const ssize_t got = ::read(descriptor, buffer.data(), buffer.size());
        if (got < 0 && errno == EINTR) {
            continue;
        }
        if (got < 0) {
            return ReadResult::Failed;
        }
        data = std::string_view(buffer.data(), static_cast<std::size_t>(got));
        return got == 0 ? ReadResult::End : ReadResult::Data;
    }
}

void copy_out(const OutputCopy* copy, std::string_view data) {
    if (copy == nullptr) {
        return;
    }
    copy_to(copy->log_file, data);
    if (copy->listener) {
        copy->listener(data);
    }
}

} // namespace

std::optional<std::string> pump_output(const OutputStreams& streams) {
    std::string collected;
    std::array<pollfd, 2> watched = {{{.fd = streams.collected, .events = POLLIN, .revents = 0},
                                      {.fd = streams.logged, .events = POLLIN, .revents = 0}}};
    std::array<char, chunk_size> buffer{};

    // poll() ignores negative descriptors, which also marks a finished stream.
    while (watched[0].fd >= 0 || watched[1].fd >= 0) {
        if (::poll(watched.data(), watched.size(), -1) < 0) {
            if (errno == EINTR) {
                continue;
            }
            return std::nullopt;
        }
        for (std::size_t index = 0; index < watched.size(); ++index) {
            pollfd& stream = watched.at(index);
            if (stream.fd < 0 || stream.revents == 0) {
                continue;
            }
            std::string_view data;
            const ReadResult result = read_chunk(stream.fd, buffer, data);
            if (result == ReadResult::Failed) {
                return std::nullopt;
            }
            if (result == ReadResult::End) {
                stream.fd = -1;
            } else if (index == 0) {
                collected.append(data);
            } else {
                copy_out(streams.copy, data);
            }
        }
    }
    return collected;
}

} // namespace kpb::process
