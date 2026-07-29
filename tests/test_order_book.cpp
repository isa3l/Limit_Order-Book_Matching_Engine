// Minimal hand-rolled test harness (no external dependency needed to start).
// Swap in Catch2 or GoogleTest once you're adding more than a handful of cases —
// worth doing before this file grows past ~10 tests.

#include "matching_engine.hpp"
#include <cassert>
#include <cstdio>

using namespace lob;

static int tests_run = 0;
static int tests_failed = 0;

#define CHECK(cond) do { \
    tests_run++; \
    if (!(cond)) { \
        tests_failed++; \
        std::printf("FAILED: %s (line %d)\n", #cond, __LINE__); \
    } \
} while (0)

void test_resting_order_no_match() {
    OrderBook book;
    MatchingEngine engine(book);
    auto report = engine.submit_order(Order{1, Side::Buy, OrderType::Limit, 100, 10, 10, 0});
    CHECK(report.status == OrderStatus::New);
    CHECK(report.trades.empty());
    CHECK(book.best_bid().value() == 100);
}

void test_full_match_single_level() {
    OrderBook book;
    MatchingEngine engine(book);
    engine.submit_order(Order{1, Side::Sell, OrderType::Limit, 100, 10, 10, 0});
    auto report = engine.submit_order(Order{2, Side::Buy, OrderType::Limit, 100, 10, 10, 1});

    CHECK(report.status == OrderStatus::Filled);
    CHECK(report.trades.size() == 1);
    CHECK(report.trades[0].quantity == 10);
    CHECK(report.trades[0].price == 100);
    CHECK(!book.best_ask().has_value()); // level should be fully consumed and erased
}

void test_partial_fill_leaves_remainder_resting() {
    OrderBook book;
    MatchingEngine engine(book);
    engine.submit_order(Order{1, Side::Sell, OrderType::Limit, 100, 5, 5, 0});
    auto report = engine.submit_order(Order{2, Side::Buy, OrderType::Limit, 100, 10, 10, 1});

    CHECK(report.status == OrderStatus::PartiallyFilled);
    CHECK(report.trades.size() == 1);
    CHECK(report.trades[0].quantity == 5);
    CHECK(book.best_bid().value() == 100); // remaining 5 qty now resting as a bid
}

void test_price_time_priority_fifo() {
    OrderBook book;
    MatchingEngine engine(book);
    // Two sell orders at the same price; first one in should fill first.
    engine.submit_order(Order{1, Side::Sell, OrderType::Limit, 100, 5, 5, 0});
    engine.submit_order(Order{2, Side::Sell, OrderType::Limit, 100, 5, 5, 1});

    auto report = engine.submit_order(Order{3, Side::Buy, OrderType::Limit, 100, 5, 5, 2});
    CHECK(report.trades.size() == 1);
    CHECK(report.trades[0].resting_id == 1); // order 1 arrived first, must fill first
}

void test_ioc_does_not_rest() {
    OrderBook book;
    MatchingEngine engine(book);
    // No resting liquidity at all — IOC should be cancelled outright, not rest.
    auto report = engine.submit_order(Order{1, Side::Buy, OrderType::IOC, 100, 10, 10, 0});
    CHECK(report.status == OrderStatus::Cancelled);
    CHECK(!book.best_bid().has_value());
}

void test_cancel_order() {
    OrderBook book;
    MatchingEngine engine(book);
    engine.submit_order(Order{1, Side::Buy, OrderType::Limit, 100, 10, 10, 0});
    CHECK(book.best_bid().has_value());

    bool cancelled = engine.cancel_order(1, Side::Buy);
    CHECK(cancelled);
    CHECK(!book.best_bid().has_value());
}

void test_price_crosses_multiple_levels() {
    OrderBook book;
    MatchingEngine engine(book);
    engine.submit_order(Order{1, Side::Sell, OrderType::Limit, 100, 5, 5, 0});
    engine.submit_order(Order{2, Side::Sell, OrderType::Limit, 101, 5, 5, 1});

    // Aggressive buy at 101 should sweep both levels.
    auto report = engine.submit_order(Order{3, Side::Buy, OrderType::Limit, 101, 10, 10, 2});
    CHECK(report.trades.size() == 2);
    CHECK(report.status == OrderStatus::Filled);
    CHECK(!book.best_ask().has_value());
}

int main() {
    test_resting_order_no_match();
    test_full_match_single_level();
    test_partial_fill_leaves_remainder_resting();
    test_price_time_priority_fifo();
    test_ioc_does_not_rest();
    test_cancel_order();
    test_price_crosses_multiple_levels();

    std::printf("\n%d/%d tests passed\n", tests_run - tests_failed, tests_run);
    return tests_failed == 0 ? 0 : 1;
}
