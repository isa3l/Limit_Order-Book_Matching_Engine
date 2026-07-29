# Limit Order Book + Matching Engine (C++)

A price-time priority matching engine, built to demonstrate correctness-first
systems design with a clear path toward the kind of latency optimization work
done at market-making and prop trading firms.

## What's implemented

- **Order types**: Limit, Market, IOC (Immediate-Or-Cancel)
- **Actions**: submit new order, cancel resting order
- **Matching**: strict price-time priority — best price first, FIFO within a
  price level. Trade price is set by the resting order (standard convention).
- **Correctness**: 22 unit tests covering resting orders, full/partial fills,
  FIFO tie-breaking, multi-level sweeps, IOC behavior, and cancellation.
- **Benchmark harness**: measures p50/p90/p99/p999/max latency per
  `submit_order()` call and overall throughput under a synthetic order stream.

## Architecture

```
Order (order.hpp)
  → PriceLevel (price_level.hpp)   — FIFO queue of orders at one price
    → OrderBook (order_book.hpp)   — bid/ask sides, best bid/ask tracking
      → MatchingEngine (matching_engine.hpp/.cpp) — matching logic, cancels
```

The engine is deliberately single-threaded and synchronous right now.
Correctness first; concurrency is a phase-2 concern (see Roadmap).

## Known design tradeoffs (read this before you judge the data structures)

This isn't the final-form version — it's a correct, tested baseline built so
that subsequent optimizations have something to be measured against.

1. **`OrderBook` uses `std::map<Price, PriceLevel>`** for both sides.
   O(log n) insert/lookup/erase per price level, but each level is a
   heap-allocated red-black tree node — pointer chasing, cache misses, and
   rebalancing cost on every insert/erase. Fine for correctness; not what
   you'd ship in a latency-sensitive engine.

   **The fix to build next:** since tick sizes are fixed, map price to a
   bounded integer offset and store levels in a flat array/vector indexed by
   `(price - min_price) / tick_size`. Best bid/ask becomes an index you
   maintain incrementally instead of `map.begin()`.

2. **`PriceLevel` uses `std::deque<Order>`**, so cancel-by-id is O(n) — it has
   to scan to find the order. Cancels are one of the highest-frequency
   operations in a real book, so this matters.

   **The fix to build next:** an intrusive doubly-linked list of orders plus
   a `hash_map<OrderId, Order*>` for O(1) lookup and O(1) unlink.

3. Both of the above are called out explicitly in code comments in
   `price_level.hpp` and `order_book.hpp` — that's intentional. Don't fix them
   yet. Get this version's tests green (done), run the benchmark to get a
   baseline (see below), *then* replace the internals behind the same
   interface and diff the before/after numbers. That before/after table is
   the single most valuable thing to put in this README once you have it.

## Build & run

Requires a C++20 compiler. CMake is the intended build system:

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j
./tests        # run unit tests
./demo         # small worked example
./benchmark [num_orders]   # default 1,000,000
```

No CMake available? Compile directly:

```bash
g++ -std=c++20 -O2 -Iinclude -o tests tests/test_order_book.cpp src/matching_engine.cpp && ./tests
g++ -std=c++20 -O3 -Iinclude -o benchmark bench/benchmark.cpp src/matching_engine.cpp && ./benchmark 1000000
```

## Baseline benchmark (this repo, `std::map` version, 200k synthetic orders)

```
Throughput:       ~4.6M orders/sec
Latency p50:      120 ns
Latency p90:      212 ns
Latency p99:      442 ns
Latency p999:     2,082 ns
Latency max:      2,354,323 ns   <-- note this outlier
```

That max-latency spike is worth investigating rather than ignoring — it's
almost certainly a `std::map` rebalancing event or an allocation stall, and
chasing it down (e.g. with `perf` or by logging which operation triggered it)
is exactly the kind of tail-latency debugging this project is meant to
practice. A flat-array price level implementation should eliminate it.

## Roadmap (in priority order)

1. **Flat-array price levels** — replace `std::map` sides with a bounded
   array indexed by price offset. Re-run the benchmark, put the before/after
   table here.
2. **Intrusive linked-list orders** — O(1) cancel instead of O(n) scan.
3. **Real market data replay** — parse a public ITCH sample and feed it
   through the engine instead of synthetic random orders, to get a
   realistic order-arrival distribution.
4. **Concurrency** — decouple order ingestion from matching using a
   lock-free SPSC queue; benchmark the mutex-based vs lock-free version.
5. **Simple market maker strategy** replaying against this book, to close
   the loop from "engine" to "something that trades."

## Testing

Hand-rolled assertion macros in `tests/test_order_book.cpp` for now — no
external dependency required to get started. Worth migrating to
Catch2/GoogleTest once the test count grows past ~15-20 cases.
