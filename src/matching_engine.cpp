#include "matching_engine.hpp"
#include <algorithm>

namespace lob {

bool MatchingEngine::prices_cross(const Order& incoming, Price resting_price) const {
    if (incoming.type == OrderType::Market) return true;
    if (incoming.side == Side::Buy)  return incoming.price >= resting_price;
    /* Side::Sell */                 return incoming.price <= resting_price;
}

void MatchingEngine::match_against_book(Order& incoming, std::vector<Trade>& trades) {
    if (incoming.side == Side::Buy) {
        auto& asks = book_.asks();
        while (incoming.quantity > 0 && !asks.empty()) {
            auto level_it = asks.begin();
            if (!prices_cross(incoming, level_it->first)) break;

            PriceLevel& level = level_it->second;
            while (incoming.quantity > 0 && !level.empty()) {
                Order& resting = level.front();
                Quantity fill_qty = std::min(incoming.quantity, resting.quantity);

                trades.push_back(Trade{
                    incoming.id, resting.id, resting.price, fill_qty, incoming.timestamp
                });

                incoming.quantity -= fill_qty;
                if (fill_qty == resting.quantity) {
                    level.pop_front();
                } else {
                    level.reduce_front_quantity(fill_qty);
                }
            }
            if (level.empty()) {
                asks.erase(level_it);
            }
        }
    } else { // incoming.side == Side::Sell
        auto& bids = book_.bids();
        while (incoming.quantity > 0 && !bids.empty()) {
            auto level_it = bids.begin();
            if (!prices_cross(incoming, level_it->first)) break;

            PriceLevel& level = level_it->second;
            while (incoming.quantity > 0 && !level.empty()) {
                Order& resting = level.front();
                Quantity fill_qty = std::min(incoming.quantity, resting.quantity);

                trades.push_back(Trade{
                    incoming.id, resting.id, resting.price, fill_qty, incoming.timestamp
                });

                incoming.quantity -= fill_qty;
                if (fill_qty == resting.quantity) {
                    level.pop_front();
                } else {
                    level.reduce_front_quantity(fill_qty);
                }
            }
            if (level.empty()) {
                bids.erase(level_it);
            }
        }
    }
}

ExecutionReport MatchingEngine::submit_order(Order order) {
    std::vector<Trade> trades;
    match_against_book(order, trades);

    OrderStatus status;
    if (order.quantity == 0) {
        status = OrderStatus::Filled;
    } else if (order.type == OrderType::Limit) {
        // Remainder rests on the book.
        book_.add_resting_order(order);
        status = trades.empty() ? OrderStatus::New : OrderStatus::PartiallyFilled;
    } else {
        // Market / IOC: any unfilled remainder is cancelled, not rested.
        status = trades.empty() ? OrderStatus::Cancelled : OrderStatus::PartiallyFilled;
    }

    return ExecutionReport{order.id, status, std::move(trades)};
}

bool MatchingEngine::cancel_order(OrderId id, Side side) {
    return book_.cancel_order(id, side);
}

} // namespace lob
