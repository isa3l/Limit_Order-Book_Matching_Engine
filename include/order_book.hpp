#pragma once

#include "order.hpp"
#include "price_level.hpp"
#include <map>
#include <optional>

namespace lob {

// The order book for a single instrument.
//
// DESIGN NOTE (the other big decision point in this project):
// We use std::map<Price, PriceLevel> here. Bids are stored with std::greater<>
// so the best bid (highest price) is begin(); asks use the default std::less<>
// so the best ask (lowest price) is begin().
//
// std::map gives O(log n) insert/erase/lookup by price, which is FINE for a
// correctness-first version and for instruments with a wide, sparse price range.
// It is NOT what you'd ship in a latency-sensitive engine, because:
//   - Each level is a separate heap-allocated red-black tree node -> pointer
//     chasing -> cache misses on every insert/lookup.
//   - Rebalancing on insert/erase has non-trivial, somewhat unpredictable cost.
//
// The standard alternative for exchange-like engines: since tick sizes are
// typically fixed, prices can be mapped to a bounded integer range and stored
// in a flat array/vector indexed by (price - min_price) / tick_size, giving
// O(1) access to any price level. Best bid/ask tracking then just needs a
// pointer/index you update incrementally rather than re-deriving from the map.
//
// Recommended path: get this map-based version correct and tested first.
// Then implement the flat-array version behind the same interface and compare
// throughput/latency in bench/. That comparison is the headline result of
// this whole project.
class OrderBook {
public:
    // Bids sorted descending (best/highest price first).
    using BidMap = std::map<Price, PriceLevel, std::greater<Price>>;
    // Asks sorted ascending (best/lowest price first).
    using AskMap = std::map<Price, PriceLevel, std::less<Price>>;

    std::optional<Price> best_bid() const {
        if (bids_.empty()) return std::nullopt;
        return bids_.begin()->first;
    }

    std::optional<Price> best_ask() const {
        if (asks_.empty()) return std::nullopt;
        return asks_.begin()->first;
    }

    BidMap& bids() { return bids_; }
    AskMap& asks() { return asks_; }

    // Adds a resting order to the appropriate side/price level.
    // Caller (MatchingEngine) is responsible for matching first; this just rests
    // whatever quantity is left.
    void add_resting_order(const Order& order) {
        if (order.side == Side::Buy) {
            auto [it, inserted] = bids_.try_emplace(order.price, order.price);
            it->second.add_order(order);
            id_to_price_[order.id] = order.price;
        } else {
            auto [it, inserted] = asks_.try_emplace(order.price, order.price);
            it->second.add_order(order);
            id_to_price_[order.id] = order.price;
        }
    }

    bool cancel_order(OrderId id, Side side) {
        auto price_it = id_to_price_.find(id);
        if (price_it == id_to_price_.end()) return false;
        Price price = price_it->second;

        bool removed = false;
        if (side == Side::Buy) {
            auto lvl_it = bids_.find(price);
            if (lvl_it != bids_.end()) {
                removed = lvl_it->second.cancel(id);
                if (lvl_it->second.empty()) bids_.erase(lvl_it);
            }
        } else {
            auto lvl_it = asks_.find(price);
            if (lvl_it != asks_.end()) {
                removed = lvl_it->second.cancel(id);
                if (lvl_it->second.empty()) asks_.erase(lvl_it);
            }
        }
        if (removed) id_to_price_.erase(price_it);
        return removed;
    }

private:
    BidMap bids_;
    AskMap asks_;
    std::unordered_map<OrderId, Price> id_to_price_; // needed for O(1) side/price lookup on cancel
};

} // namespace lob
