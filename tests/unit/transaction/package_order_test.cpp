// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/package_order.hpp"

#include <cstddef>
#include <vector>

#include <catch2/catch_test_macros.hpp>

using kpb::transaction::dependency_order;
using kpb::transaction::OrderNode;
using Order = std::vector<std::size_t>;

TEST_CASE("dependencies come first (D116)", "[transaction]") {
    const std::vector<OrderNode> nodes = {
        {.names = {"app"}, .dependencies = {"lib", "glibc"}},
        {.names = {"lib", "so:liblib.so.1"}, .dependencies = {"glibc"}},
        {.names = {"glibc"}, .dependencies = {}},
    };
    CHECK(dependency_order(nodes) == Order{2, 1, 0});
}

TEST_CASE("provided names count as dependencies", "[transaction]") {
    const std::vector<OrderNode> nodes = {
        {.names = {"app"}, .dependencies = {"so:libz.so.1"}},
        {.names = {"zlib", "so:libz.so.1"}, .dependencies = {}},
    };
    CHECK(dependency_order(nodes) == Order{1, 0});
}

TEST_CASE("independent packages and cycles keep the command line order", "[transaction]") {
    const std::vector<OrderNode> independent = {{.names = {"b"}, .dependencies = {}},
                                                {.names = {"a"}, .dependencies = {"missing"}}};
    CHECK(dependency_order(independent) == Order{0, 1});

    const std::vector<OrderNode> cycle = {{.names = {"a"}, .dependencies = {"b"}},
                                          {.names = {"b"}, .dependencies = {"a"}}};
    CHECK(dependency_order(cycle) == Order{1, 0});
}
