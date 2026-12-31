# Trading Engine Architecture — Phase 4

## 1. Scope

The current architecture is a single-process, single-threaded, single-instrument limit order matching engine. It accepts manual orders, generated orders and recorded ADD/CANCEL instructions. The same core engine processes all three sources. This design establishes functional correctness and a performance baseline before changing memory allocation, data structures or concurrency.

## 2. Components and dependencies

| Component | Responsibility |
| --- | --- |
| `Order`, `Side`, core types | Integer order ID, price, quantity and buy/sell direction |
| `OrderBook` | Resting orders, ordered price levels, FIFO priority, ID index, cancellation and quantity reduction |
| `Engine` | Incoming order validation, matching, residual insertion, cancellation and trade history |
| `Command` / `parse_command()` | Parse textual CLI commands; reject malformed arguments |
| `OrderFlowGenerator` | Seeded synthetic order generation with sequential IDs |
| `SimulationRunner` | Drive the engine with generated orders; collect counters and optional latency samples |
| `CsvParser` | Load and validate CSV records into typed `MarketEvent` objects |
| `ReplayRunner` | Execute prevalidated market events in sequence against the supplied engine |
| `TradeReporter` | Print executions, trade ranges and simulation/replay results through an injected stream |
| `Orderbookreporter` | Render independent order-book snapshots and top-of-book statistics |
| `simulation_benchmark` | Separate executable for repeatable synthetic workloads |

The `trading_core` static library contains the engine and simulator components; `trading_engine` provides the REPL. Core types reside in `trading`; simulator components reside in `trading::simulator`. Runners receive existing engine/generator references rather than owning independent matching state. Their referenced objects must outlive them.

## 3. Order model and book representation

| Type | Representation |
| --- | --- |
| `OrderId` | `std::uint64_t` |
| `Price` | `std::int64_t` (integer price units, tick size 5) |
| `Quantity` | `std::uint64_t` |
| `Side` | `Buy` or `Sell` |

`Order` contains `orderid`, `quantity`, `price` and `side`. The matching engine returns an `Orderprocessingresult` with an acceptance flag, remaining quantity and generated `trade` records. Each trade records both order IDs, execution price and quantity.

```text
OrderBook
  bids: map<Price, list<Order>, descending>
    best/highest bid -> oldest ... newest resting buy
    lower bid        -> oldest ... newest resting buy
  asks: map<Price, list<Order>, ascending>
    best/lowest ask  -> oldest ... newest resting sell
    higher ask       -> oldest ... newest resting sell
  index: unordered_map<OrderId, {side, price, list iterator}>
```

The ordered maps provide direct access to the best price and logarithmic lookup/insertion by price level. Each list preserves time priority and supports constant-time erasure when its iterator is known. The hash index provides expected constant-time active-ID lookup; a cancellation can still require a price-level map lookup/removal. Empty price levels and their order-index entries must be removed consistently. Hash-table worst cases and rehash costs are not constant-time guarantees.

The current node-based structures offer stable list iterators and simple correctness reasoning but introduce allocation overhead and pointer chasing. Cache locality and allocation behaviour are Phase 5 investigation targets, not yet measured causes of tail latency.

## 4. Matching flow

```text
Incoming limit order
        |
        v
Validate ID, side, price and quantity
        | invalid -> reject
        v
Inspect best opposite price level
        |
        +-- no crossing price -> rest remaining order
        |
        v
Match against oldest resting order at best price
        |
        v
Execute min(incoming remaining, resting remaining)
        |
        v
Record trade at resting price; reduce both quantities
        |
        +-- resting order exhausted -> remove from book/index
        |
        +-- incoming quantity remains -> repeat crossing check
        |
        v
Return result and updated trade history
```

Price priority chooses the highest buy and lowest sell; time priority chooses the oldest resting order within the selected level. A buy crosses when its limit is at least the best ask; a sell crosses when its limit is at most the best bid. Unexecuted quantity rests at the incoming limit. Cancellation removes an active resting order by ID; cancelling an unknown ID reports failure without generating a trade.

## 5. Simulation and reporting

The seeded `OrderFlowGenerator` provides synthetic orders with configurable reference price, tick offsets, quantity range, buy probability and starting ID. Its random engine and next-ID state persist between calls. Fixed seeds enable repeatable workloads under the same standard-library implementation.

`SimulationRunner::run()` processes orders sequentially and records accepted/rejected orders, executions, traded volume and elapsed time. Throughput mode avoids collecting per-order latency samples. Latency mode times each engine call and stores one sample per submitted order. Statistics use nearest-rank percentiles on a sorted copy of samples so original chronological order is preserved.

`TradeReporter` writes to an injected `std::ostream`. Summary mode omits individual simulation trades; verbose mode displays only the new trade-history interval `[start, end)` for the current run. Saving indices instead of iterators avoids holding invalidated vector iterators across history growth.

`OrderBook::snapshot(depth)` aggregates price levels into independent bid/ask vectors with price, total quantity and order count. The snapshot limits each side independently; it does not change resting orders or FIFO priority. Quantity aggregation detects overflow. The book reporter consumes snapshots outside the engine hot path. Missing best prices, spread or mid-price are shown as unavailable when their inputs do not exist.

## 6. CSV replay

### Dataset contract

```csv
sequence,timestamp_ns,event,order_id,side,price,quantity
1,1000,ADD,101,BUY,100,50
2,2000,CANCEL,101,,,
```

- Exact seven-column header and record shape; strict uppercase event/side tokens.
- Sequence starts at 1 and increments by one; timestamps are nondecreasing, with equal values permitted.
- Numeric conversion checks the full field and destination integer range. CANCEL requires empty side, price and quantity.
- LF/CRLF line endings and a final record without a newline are supported. Blank records and malformed rows are rejected; quoting and general CSV escaping are not supported. A header-only dataset contains zero events.
- Trading-rule checks such as tick alignment, positive order quantity and duplicate active IDs remain the engine's responsibility, not CSV syntax validation.

### Representation and dispatch

```cpp
struct AddEvent { Order order; };
struct CancelEvent { OrderId order_id; };
using EventPayload = std::variant<AddEvent, CancelEvent>;

struct MarketEvent {
    std::uint64_t sequence;
    std::uint64_t timestamp_ns;
    EventPayload payload;
};
```

`CsvParser::load_csv()` preloads all records into a `std::vector<MarketEvent>` and checks sequence/timestamp ordering before execution. Temporary `std::string_view` fields refer to the current line buffer; event objects store typed values, not borrowed text. Parsing failures report the physical CSV line number where applicable.

`ReplayRunner::run(const std::vector<MarketEvent>&)` dispatches the active variant alternative with `std::visit` and `if constexpr`. ADD invokes `Engine::process_order`; CANCEL invokes `Engine::cancel_order`. Ordinary engine rejections are counted and replay continues. The runner trusts the caller to supply validated, ordered events and does not sort them.

```text
CSV file -> parse and validate whole file -> vector<MarketEvent>
                                                |
                                                v
                                          ReplayRunner
                                      ADD / CANCEL dispatch
                                                |
                                                v
                                              Engine
                                                |
                                                v
                                          ReplayResult
```

Preloading prevents malformed CSV input from partially changing the engine. It does not provide rollback if execution itself throws after earlier events have already succeeded. CLI commands use a shared engine; replay is deterministic only for equivalent starting state and input. Timestamps are validated but not used to pace execution. This is an order-instruction replay format, not a decoder for an exchange market-data protocol.

## 7. Metrics and timing boundaries

| Measurement | Included | Excluded |
| --- | --- | --- |
| Simulation duration | Generation, engine calls, counters and optional timing/sample collection | Initial setup, reporting and percentile sorting |
| Per-order latency | Engine call, including matching, book updates and trade creation/history | Generation, outer counters, reporting and percentile sorting |
| CSV loading duration | File reading, parsing, validation and event storage | Engine execution |
| Replay duration | Variant dispatch, engine calls, cancellations and counters | CSV loading, reporting and initial setup |

`std::chrono::steady_clock` provides monotonic elapsed-time measurement. The replay's combined duration is the sum of loading and execution measurements. Throughput is count divided by measured seconds. Replay event count includes both ADD and CANCEL instructions; separate rates share the total replay duration. Zero duration or an empty run produces unavailable throughput rather than division by zero. Acceptance and cancellation rates use their respective instruction counts as denominators. Traded volume uses checked accumulation with `std::optional<Quantity>` to represent overflow without halting execution.

See [benchmark methodology and baseline](benchmarks.md) for measured results, exact workload boundaries and limitations.

## 8. Complexity and scaling

Let `P` be the number of occupied price levels, `K` the number of fills, `N` the number of replay records and `B` the input bytes.

| Operation | Expected cost / qualification |
| --- | --- |
| Rest an order | O(log P) price-level lookup/insertion plus list append and expected/amortized hash insertion |
| Cancel by ID | Expected O(1) hash lookup, plus price-level lookup/removal (O(log P) upper bound) and list erasure |
| Best price | O(1) access to ordered map begin (nonempty side) |
| Matching | Depends on K and price-level/index operations; cannot be O(1) for arbitrary incoming size |
| Snapshot | Linear in resting orders visited and price levels copied, not just requested depth |
| CSV loading | O(B) amortized time and O(N + maximum line length) storage |
| Replay dispatch | O(N) iteration plus engine operations and trade accumulation |
| Latency statistics | O(N log N) sorting time and O(N) copied sample storage |

Complexities describe the present data structures, not guaranteed latency bounds. Trade-history storage grows with executions; latency sample storage grows with orders in Latency mode. Replay preloading uses memory proportional to its dataset size.

## 9. Correctness and future work

The GoogleTest/CTest suites cover core matching, snapshots, reporting, simulation metrics, parsing and replay. Seven deterministic replay fixtures exercise basic matching, FIFO, multi-level matching, engine rejections, invalid sequence, invalid timestamp and malformed cancellation. End-to-end CLI tests exercise interactions between the components. Regression tests should pass in Debug and Release before baseline tagging or memory optimization.

The next phase focuses on object layout, lifetime, allocation and cache locality. Compare each isolated optimization against a revision-pinned, repeatable baseline while preserving observable matching and replay behaviour. Multithreading, atomic communication, network protocols, bounded storage, structured export and production risk controls remain outside the current architecture.
