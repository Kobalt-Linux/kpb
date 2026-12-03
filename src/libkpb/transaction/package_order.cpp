// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction/package_order.hpp"

#include <algorithm>
#include <cstdint>

namespace kpb::transaction {

namespace {

enum class Mark : std::uint8_t { Unvisited, Visiting, Done };

class OrderBuilder {
public:
    explicit OrderBuilder(std::span<const OrderNode> nodes)
        : nodes_(nodes), marks_(nodes.size(), Mark::Unvisited) {}

    std::vector<std::size_t> build() {
        for (std::size_t index = 0; index < nodes_.size(); ++index) {
            visit(index);
        }
        return std::move(order_);
    }

private:
    void visit(std::size_t index) {
        if (marks_[index] != Mark::Unvisited) {
            return; // done, or a cycle: keep the given order
        }
        marks_[index] = Mark::Visiting;
        for (const std::string& dependency : nodes_[index].dependencies) {
            for (std::size_t other = 0; other < nodes_.size(); ++other) {
                if (other != index && std::ranges::contains(nodes_[other].names, dependency)) {
                    visit(other);
                }
            }
        }
        marks_[index] = Mark::Done;
        order_.push_back(index);
    }

    std::span<const OrderNode> nodes_;
    std::vector<Mark> marks_;
    std::vector<std::size_t> order_;
};

} // namespace

std::vector<std::size_t> dependency_order(std::span<const OrderNode> nodes) {
    return OrderBuilder(nodes).build();
}

} // namespace kpb::transaction
