#pragma once

#include "order.hpp"
#include <deque>
#include <unordered_map>

namespace lob {

// A single price level holds resting orders in strict time priority (FIFO).
//
// DESIGN NOTE (this is the part you should interrogate and likely replace):
// std::deque<Order> here is simple and correct, but cancel-by-id is O(n) because
// we have to scan the deque to find the order. In a real matching engine, cancel
// is one of the most frequent operations, so O(n) cancel is a real bottleneck.
//
// Better approaches to benchmark against this baseline:
//   1. Intrusive doubly-linked list of orders, with each Order holding prev/next
//      pointers, and a hash map from OrderId -> Order* for O(1) lookup + O(1)
//      unlink on cancel. This is close to what real exchanges do.
//   2. A free-list-backed pool allocator for Order nodes to avoid heap churn.
//
// Start here, get correctness + tests passing, THEN replace the internals and
// diff the benchmark numbers. That before/after comparison is the most valuable
// artifact in this whole project.
class PriceLevel {
public:
    explicit PriceLevel(Price price) : price_(price) {}

    Price price() const { return price_; }
    bool empty() const { return orders_.empty(); }
    Quantity total_quantity() const { return total_qty_; }

    void add_order(const Order& order) {
        orders_.push_back(order);
        total_qty_ += order.quantity;
    }

    // Returns a reference to the order at the front of the queue (oldest = next to fill).
    Order& front() { return orders_.front(); }

    void pop_front() {
        total_qty_ -= orders_.front().quantity;
        orders_.pop_front();
    }

    // O(n) by design for now — see class comment above.
    bool cancel(OrderId id) {
        for (auto it = orders_.begin(); it != orders_.end(); ++it) {
            if (it->id == id) {
                total_qty_ -= it->quantity;
                orders_.erase(it);
                return true;
            }
        }
        return false;
    }

    void reduce_front_quantity(Quantity filled_qty) {
        orders_.front().quantity -= filled_qty;
        total_qty_ -= filled_qty;
    }

    std::deque<Order>& orders() { return orders_; }

private:
    Price price_;
    std::deque<Order> orders_;
    Quantity total_qty_ = 0;
};

} // namespace lob
