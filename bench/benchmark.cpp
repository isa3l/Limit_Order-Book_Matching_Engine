// Benchmark harness: feeds a synthetic order stream through the engine and
// reports latency percentiles (p50/p99/p999) per submit_order() call, plus
// overall throughput.
//
// This is the file to run BEFORE and AFTER any data-structure change (e.g.
// std::map -> flat array price levels) and diff the numbers in your README.
// A before/after latency table is the single highest-signal thing you can
// put in this project.

#include "matching_engine.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

using namespace lob;
using Clock = std::chrono::steady_clock;

int main(int argc, char** argv) {
    const int num_orders = (argc > 1) ? std::atoi(argv[1]) : 1'000'000;

    OrderBook book;
    MatchingEngine engine(book);

    std::mt19937 rng(42);
    // Prices clustered near 10000 so a good fraction of orders actually cross
    // and generate matches, not just rest.
    std::uniform_int_distribution<Price> price_dist(9950, 10050);
    std::uniform_int_distribution<Quantity> qty_dist(1, 100);
    std::bernoulli_distribution side_dist(0.5);

    std::vector<long long> latencies_ns;
    latencies_ns.reserve(num_orders);

    Timestamp t = 0;
    auto start = Clock::now();

    for (int i = 0; i < num_orders; ++i) {
        Order order{
            engine.next_order_id(),
            side_dist(rng) ? Side::Buy : Side::Sell,
            OrderType::Limit,
            price_dist(rng),
            qty_dist(rng),
            0, // original_qty set below
            t++
        };
        order.original_qty = order.quantity;

        auto op_start = Clock::now();
        engine.submit_order(order);
        auto op_end = Clock::now();

        latencies_ns.push_back(
            std::chrono::duration_cast<std::chrono::nanoseconds>(op_end - op_start).count());
    }

    auto end = Clock::now();
    double total_seconds = std::chrono::duration<double>(end - start).count();

    std::sort(latencies_ns.begin(), latencies_ns.end());
    auto pct = [&](double p) {
        size_t idx = static_cast<size_t>(p * latencies_ns.size());
        idx = std::min(idx, latencies_ns.size() - 1);
        return latencies_ns[idx];
    };

    std::printf("Orders processed: %d\n", num_orders);
    std::printf("Total time:       %.3f s\n", total_seconds);
    std::printf("Throughput:       %.0f orders/sec\n", num_orders / total_seconds);
    std::printf("Latency p50:      %lld ns\n", pct(0.50));
    std::printf("Latency p90:      %lld ns\n", pct(0.90));
    std::printf("Latency p99:      %lld ns\n", pct(0.99));
    std::printf("Latency p999:     %lld ns\n", pct(0.999));
    std::printf("Latency max:      %lld ns\n", latencies_ns.back());

    return 0;
}
