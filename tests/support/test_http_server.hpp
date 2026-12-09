// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <thread>

namespace kpb::tests {

/// One canned answer of the test server.
struct TestResponse {
    int status = 200;
    std::string body;
    std::string location; ///< A Location header, for redirects.
};

/// A tiny HTTP/1.0 server on 127.0.0.1 for download tests: no network leaves
/// the machine. It answers each request by its path from `routes`, with 404
/// for any other path, and closes the connection after each answer. It runs in
/// a thread until destroyed.
class TestHttpServer {
public:
    explicit TestHttpServer(std::map<std::string, TestResponse> routes);
    ~TestHttpServer();

    TestHttpServer(const TestHttpServer&) = delete;
    TestHttpServer& operator=(const TestHttpServer&) = delete;
    TestHttpServer(TestHttpServer&&) = delete;
    TestHttpServer& operator=(TestHttpServer&&) = delete;

    /// "http://127.0.0.1:<port><path>".
    [[nodiscard]] std::string url(const std::string& path) const;

private:
    void serve() const;
    void answer(int connection) const;

    std::map<std::string, TestResponse> routes_;
    int listener_ = -1;
    std::uint16_t port_ = 0;
    std::thread thread_;
};

} // namespace kpb::tests
