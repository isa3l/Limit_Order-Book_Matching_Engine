#pragma once

#include "order.hpp"
#include "order_book.hpp"

namespace lob {

// Drives matching logic against a single OrderBook.
//
// Matching convention used here (standard price-time priority):
//   - An incoming BUY matches against the lowest-priced resting SELL orders
//     first, as long as incoming.price >= resting.price (for Limit/IOC).
//   - An incoming SELL matches against the highest-priced resting BUY orders
//     first, as long as incoming.price <= resting.price.
//   - At a given price level, orders fill in the order they arrived (FIFO).
//   - Trade price = the RESTING order's price (the resting order "sets" the
//     price; this is the standard convention — the aggressor takes whatever
//     price is already on the book).
//
// This class is intentionally single-threaded and synchronous. Get this
// correct first. Concurrency (e.g. a lock-free queue feeding this from a
// separate "network" thread) is a good phase-2 addition once correctness
// and single-threaded performance are both solid and tested.
class MatchingEngine {
public:
    explicit MatchingEngine(OrderBook& book) : book_(book) {}

    // Submits a new order. Returns an ExecutionReport describing what happened
    // (fills, remaining status). This is the main entry point.
    ExecutionReport submit_order(Order order);

    // Cancels a resting order by id. Returns true if it was found and removed.
    bool cancel_order(OrderId id, Side side);

    OrderId next_order_id() { return next_id_++; }

private:
    OrderBook& book_;
    OrderId next_id_ = 1;

    // Matches an incoming order against the opposite side of the book,
    // mutating both the incoming order's remaining quantity and the resting
    // levels/orders it fills against. Appends generated trades to `trades`.
    void match_against_book(Order& incoming, std::vector<Trade>& trades);

    bool prices_cross(const Order& incoming, Price resting_price) const;
};

} // namespace lob
