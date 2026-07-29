#include "matching_engine.hpp"
#include <iostream>

using namespace lob;

static void print_report(const ExecutionReport& report) {
    std::cout << "Order " << report.order_id << " status="
              << static_cast<int>(report.status)
              << " trades=" << report.trades.size() << "\n";
    for (const auto& t : report.trades) {
        std::cout << "  TRADE aggressor=" << t.aggressor_id
                  << " resting=" << t.resting_id
                  << " price=" << t.price
                  << " qty=" << t.quantity << "\n";
    }
}

int main() {
    OrderBook book;
    MatchingEngine engine(book);
    Timestamp t = 0;

    // Rest a couple of sell orders on the book.
    engine.submit_order(Order{engine.next_order_id(), Side::Sell, OrderType::Limit, 10100, 50, 50, t++});
    engine.submit_order(Order{engine.next_order_id(), Side::Sell, OrderType::Limit, 10105, 30, 30, t++});

    // Rest a buy order below the market — should NOT match.
    engine.submit_order(Order{engine.next_order_id(), Side::Buy, OrderType::Limit, 10090, 20, 20, t++});

    std::cout << "Best bid: " << book.best_bid().value_or(-1) << "\n";
    std::cout << "Best ask: " << book.best_ask().value_or(-1) << "\n\n";

    // Incoming aggressive buy order that should sweep the best ask, partially
    // filling the first level and then hitting the second.
    Order incoming{engine.next_order_id(), Side::Buy, OrderType::Limit, 10105, 60, 60, t++};
    auto report = engine.submit_order(incoming);
    print_report(report);

    std::cout << "\nBest bid after: " << book.best_bid().value_or(-1) << "\n";
    std::cout << "Best ask after: " << book.best_ask().value_or(-1) << "\n";

    return 0;
}
