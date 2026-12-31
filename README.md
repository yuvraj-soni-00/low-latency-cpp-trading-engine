# Low-Latency C++ Trading Engine

A C++20, single-threaded limit order matching engine and trading simulator, designed as a foundation for measurable low-latency systems engineering. The project implements price–time priority, deterministic order replay, and reproducible synthetic performance workloads before introducing memory and concurrency optimizations.

## Features

- Limit order book with best bid/ask lookup, cancellation, quantity reduction and price-level snapshots.
- Price–time priority matching, partial fills, multi-level executions and trade history.
- Integer prices and quantities, tick-size validation and active order-ID indexing.
- Interactive CLI, deterministic synthetic order generation and summary/verbose trade reporting.
- CSV-based ADD/CANCEL replay with strict schema, sequence and timestamp validation.
- Throughput measurement, per-order latency sampling and nearest-rank P50/P95/P99/P99.9 statistics for synthetic workloads.
- GoogleTest/CTest regression tests and GitHub Actions CI configuration.

## Architecture

```text
Interactive CLI   Synthetic order flow   CSV event file
       |                   |                    |
 Command parser     OrderFlowGenerator       CsvParser
       |                   |                    |
       |            SimulationRunner       ReplayRunner
       |                   |                    |
       +-------------------+--------------------+
                           |
                         Engine
                           |
              +------------+------------+
              |                         |
         Limit order book          Trade history
              |                         |
       Order book reporter         Trade reporter
```

The engine uses ordered price-level maps, FIFO lists of resting orders and a hash index for active order IDs. Reporting is kept outside the processing loops. See [architecture](docs/architecture.md) for the component responsibilities and measurement boundaries.

## Build and run

Requirements: C++20 compiler, CMake, Git and an internet connection for the initial GoogleTest FetchContent setup (unless dependencies are already available). The development environment uses GCC 15.2 with MinGW-w64 on Windows; Linux CI is also configured.

From the repository root in PowerShell:

```powershell
cmake -S . -B build/debug -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
.\build\debug\trading_engine.exe
```

Release build:

```powershell
cmake -S . -B build/release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
.\build\release\trading_engine.exe
```

On Linux, use the default installed generator instead of `-G "MinGW Makefiles"`, and run `./build/release/trading_engine`.

## CLI commands

| Command | Description |
| --- | --- |
| `BUY <ID> <Price> <Quantity>` | Submit a buy limit order |
| `SELL <ID> <Price> <Quantity>` | Submit a sell limit order |
| `CANCEL <ID>` | Cancel an active resting order |
| `SIMULATE <Order_Count> [SUMMARY\|VERBOSE]` | Generate and process synthetic orders; Summary is the default |
| `BOOK [DEPTH]` | Show aggregated depth (default: five levels per side) |
| `BEST` | Show best prices, quantities, spread and mid-price |
| `REPLAY <CSV_FILE_PATH>` | Load, validate and replay a CSV event dataset |
| `HELP` | List commands |
| `EXIT` | Exit the simulator |

Prices must be positive and aligned to the tick size (5). Quantities must be positive. Active order IDs must be unique.

### Example: matching

```text
BUY 101 100 40
SELL 102 105 30
BEST
BUY 103 105 20
BOOK
EXIT
```

From an empty book, the last buy executes 20 units against the resting sell at 105, leaving 10 units on the ask side and 40 units at the original bid.

### Example: deterministic replay

Start a fresh simulator from the repository root:

```text
REPLAY data/replay/basic_matching.csv
BEST
BOOK
EXIT
```

Expected result: six events, four accepted ADD instructions, one successful and one failed cancellation, two trades and total executed volume of 30. The final book has a bid at 105 with quantity 5 and no asks.

CSV schema:

```csv
sequence,timestamp_ns,event,order_id,side,price,quantity
1,1000,ADD,101,BUY,100,50
2,2000,ADD,102,SELL,105,30
3,3000,ADD,103,BUY,105,20
4,4000,CANCEL,101,,,
```

The header is exact, timestamps use nanoseconds, sequence starts at 1 and is contiguous, and timestamps must be nondecreasing. CANCEL records leave side, price and quantity empty. Both LF and CRLF are supported; quoted CSV fields are not. Paths containing spaces may be enclosed in double quotes in the CLI.

The CLI retains engine state across commands. Start a new process for each independent replay or comparison. Replay runs at maximum processing speed rather than waiting for recorded timestamps.

## Testing

```powershell
ctest --test-dir build/debug --output-on-failure
ctest --test-dir build/release --output-on-failure
```

The consolidated Phase 4 suite is in `test/phase4_tests.cpp` and contains 143 GoogleTest cases and three embedded CLI integration scripts, in addition to the earlier core and simulator tests. It covers reporting, order-book snapshots, latency statistics, CSV validation, replay correctness, and CLI behaviour. The tests intentionally do not assert machine-dependent execution speeds.

To run only the Phase 4 suite:

```powershell
ctest --test-dir build/debug -L phase4 --output-on-failure
```

## Performance baseline

Median order throughput from five measured synthetic Throughput-mode repetitions (100,000 incoming orders per run):

| Workload | Debug orders/s | Release orders/s | Release P99 latency (ns) |
| --- | ---: | ---: | ---: |
| Insertion-heavy | 672,207 | 4,396,400 | 300 |
| Multi-level | 575,003 | 2,071,180 | 700 |
| Mixed | 571,015 | 3,390,840 | 800 |
| Matching-heavy | 231,667 | 1,202,170 | 2,800 |

The matching-heavy Release workload also produced a median 4,808,660 trades/s (four trades per incoming order). P99 figures come from separate Latency-mode runs, using the median of per-run percentiles, not pooled samples.

Measured on an AMD Ryzen 7 7730U under Windows 11 using GCC 15.2. These are in-process synthetic results, not exchange round-trip measurements. The original benchmark working tree was dirty, and the exact source revision was not pinned; the results are a preliminary baseline. See [benchmark methodology, results and limitations](docs/benchmarks.md).

Run the benchmark separately from correctness tests:

```powershell
cmake --build build/release --target simulation_benchmark
.\build\release\simulation_benchmark.exe
```

## Project layout

```text
include/                   Core and simulator interfaces
src/                       Engine, order book, CLI and simulator implementations
test/                      GoogleTest and CLI integration tests
data/replay/                Deterministic replay fixtures
benchmarks/                 Synthetic workload driver and baseline artifacts
docs/                       Architecture and performance documentation
.github/workflows/         Continuous integration
CMakeLists.txt              Build and test configuration
```

## Development roadmap

| Phase | Scope |
| --- | --- |
| 0–3 | Build foundation, limit order book, matching engine and test/CI infrastructure |
| 4 | Simulator, reporting, measurement, CSV replay and regression coverage |
| 5 | Memory layout, allocation overhead, cache locality and memory pools |
| 6–8 | Multithreading, atomics, memory ordering and lock-free communication |
| 9 | Profiling, optimization and controlled baseline comparison |
| 10–11 | Exchange-style networking, production hardening and final documentation |

The present implementation is single-threaded and single-instrument. It is not a live exchange gateway or a production trading system. Trade history and preloaded replay datasets consume memory as they grow; no transactional rollback is provided for mid-execution exceptions. Network protocols, risk controls, real exchange feeds, allocator optimization and concurrency are future work.
