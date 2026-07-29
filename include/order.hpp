#pragma once

#include <cstdint>
#include <chrono>
#include <vector>

namespace lob {

using OrderId  = std::uint64_t;
using Price    = std::int64_t;   // fixed-point ticks, not double — avoid float rounding in price comparisons
using Quantity = std::uint64_t;
using Timestamp = std::uint64_t; // nanoseconds since engine epoch, used for time priority + latency stats

enum class Side : std::uint8_t { Buy, Sell };

enum class OrderType : std::uint8_t {
    Limit,      // rests on the book if it doesn't fully match
    Market,     // matches immediately against best available price(s), no resting
    IOC         // Immediate-Or-Cancel: matches what it can at limit price, cancels remainder
};

enum class OrderStatus : std::uint8_t {
    New,
    PartiallyFilled,
    Filled,
    Cancelled,
    Rejected
};

struct Order {
    OrderId     id;
    Side        side;
    OrderType   type;
    Price       price;       // ignored for Market orders
    Quantity    quantity;    // remaining quantity — mutated as fills happen
    Quantity    original_qty;
    Timestamp   timestamp;   // used to break ties at the same price level (FIFO)
    OrderStatus status = OrderStatus::New;

    bool is_fully_filled() const { return quantity == 0; }
};

struct Trade {
    OrderId   aggressor_id;   // the order that triggered the match (incoming order)
    OrderId   resting_id;     // the order that was sitting on the book
    Price     price;          // trade executes at the resting order's price (price-time priority convention)
    Quantity  quantity;
    Timestamp timestamp;
};

// Result of submitting an order: what happened, plus any trades generated.
struct ExecutionReport {
    OrderId            order_id;
    OrderStatus        status;
    std::vector<Trade> trades;
};

} // namespace lob
