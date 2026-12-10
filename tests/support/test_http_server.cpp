// SPDX-License-Identifier: GPL-3.0-or-later
#include "test_http_server.hpp"

#include <array>
#include <stdexcept>
#include <string_view>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace kpb::tests {

namespace {

constexpr std::string_view request_end = "\r\n\r\n";

std::string read_request(int connection) {
    std::string request;
    std::array<char, 1024> buffer{};
    while (!request.contains(request_end)) {
        const ssize_t got = ::recv(connection, buffer.data(), buffer.size(), 0);
        if (got <= 0) {
            break;
        }
        request.append(buffer.data(), static_cast<std::size_t>(got));
    }
    return request;
}

/// The path of "GET <path> HTTP/1.x".
std::string path_of(const std::string& request) {
    const auto start = request.find(' ');
    const auto end = request.find(' ', start + 1);
    if (start == std::string::npos || end == std::string::npos) {
        return {};
    }
    return request.substr(start + 1, end - start - 1);
}

void send_all(int connection, std::string_view data) {
    while (!data.empty()) {
        const ssize_t sent = ::send(connection, data.data(), data.size(), MSG_NOSIGNAL);
        if (sent <= 0) {
            return;
        }
        data.remove_prefix(static_cast<std::size_t>(sent));
    }
}

} // namespace

TestHttpServer::TestHttpServer(std::map<std::string, TestResponse> routes)
    : routes_(std::move(routes)) {
    listener_ = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t length = sizeof(address);
    if (listener_ < 0 ||
        ::bind(listener_, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0 ||
        ::listen(listener_, 8) != 0 ||
        ::getsockname(listener_, reinterpret_cast<sockaddr*>(&address), &length) != 0) {
        throw std::runtime_error("cannot start the test HTTP server");
    }
    port_ = ntohs(address.sin_port);
    thread_ = std::thread([this] { serve(); });
}

TestHttpServer::~TestHttpServer() {
    // Wakes accept() up with an error, which ends the loop.
    ::shutdown(listener_, SHUT_RDWR);
    thread_.join();
    ::close(listener_);
}

std::string TestHttpServer::url(const std::string& path) const {
    return "http://127.0.0.1:" + std::to_string(port_) + path;
}

void TestHttpServer::serve() const {
    while (true) {
        const int connection = ::accept4(listener_, nullptr, nullptr, SOCK_CLOEXEC);
        if (connection < 0) {
            return;
        }
        answer(connection);
        ::close(connection);
    }
}

void TestHttpServer::answer(int connection) const {
    const auto route = routes_.find(path_of(read_request(connection)));
    const TestResponse response = route != routes_.end()
                                      ? route->second
                                      : TestResponse{.status = 404, .body = {}, .location = {}};
    std::string head = "HTTP/1.0 " + std::to_string(response.status) + " Test\r\n";
    if (!response.location.empty()) {
        head += "Location: " + response.location + "\r\n";
    }
    head += "Content-Length: " + std::to_string(response.body.size()) + "\r\n\r\n";
    send_all(connection, head);
    send_all(connection, response.body);
}

} // namespace kpb::tests
