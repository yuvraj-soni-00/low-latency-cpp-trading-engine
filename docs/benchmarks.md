# Trading Engine Benchmarks — Baseline V1

This document establishes the pre-memory-optimization baseline for the single-threaded C++ trading engine. It measures synthetic in-process workloads, not exchange round-trip or network latency.

## 1. Results at a glance

The Release build sustained median rates of **4.40 million insertion-heavy orders/s**, **3.39 million mixed orders/s**, and **1.20 million matching-heavy incoming orders/s** (4.81 million trades/s). Compiler-optimized builds improved order throughput by 3.60x–6.54x over Debug. Tail latency remains an important investigation target.

## 2. Environment and provenance

| Item | Configuration |
| --- | --- |
| CPU | AMD Ryzen 7 7730U with Radeon Graphics (8 cores / 16 logical processors) |
| Physical memory (OS-reported) | 14,877,257,728 bytes (13.86 GiB) |
| OS | Windows 11 Home Single Language, 10.0.26300, build 26300 |
| Compiler | GCC 15.2.0, MinGW-W64 x86_64-ucrt-posix-seh |
| CMake | 4.2.3 |
| Debug cache flags | `-g` |
| Release cache flags | `-O3 -DNDEBUG` |
| Base Git HEAD | `5ab73bd36186e446e672631b4fc423f2444381b8` |
| Source status | Dirty working tree; exact benchmark source not pinned |

The environment metadata was supplied on 2026-12-24. Actual run timestamps, complete compiler command lines, CPU affinity, power policy and background load were not captured. The CMake cache flags do not necessarily include all target-specific options.

**Reproducibility caveat:** the benchmark source was untracked and several core files were modified when the Git metadata was collected. The recorded HEAD identifies a base commit, not the exact code used for these measurements. Preserve the tested working tree if available; otherwise commit the intended source and rerun to obtain a revision-pinned baseline. Do not silently replace the original logs.

## 3. Workload design

The following parameters describe the benchmark design implemented in Phase 4.6.7. The logs confirm workload names, order counts and aggregate outcomes; they do not independently encode every configuration field.

| Workload | Reference price | Tick offsets | Quantity | Buy probability | Initial book |
| --- | ---: | --- | --- | ---: | --- |
| InsertionHeavy | 100 | 0 to 0 | 1–100 | 1.0 | Empty |
| MultiLevel | 100000 | -10000 to 10000 | 1–100 | 1.0 | Empty |
| Mixed | 100 | -2 to 2 | 1–100 | 0.5 | Empty |
| MatchingHeavy | 100 | 0 to 0 | 4 | 1.0 | 400,000 unit-quantity sells at price 100 |

Tick size is 5; the MultiLevel configuration therefore spans 20,001 possible prices (50,000–150,000). MatchingHeavy uses four resting sells per incoming buy, with incoming IDs starting at 400,001; the initial book is prepared outside the measured interval.

## 4. Measurement methodology

| Parameter | Value |
| --- | --- |
| Incoming orders per run | 100,000 |
| Generator | `std::mt19937_64`, seed 42 |
| Repetitions | 1 warm-up (design), 5 measured per configuration |
| Workload isolation | Fresh engine and generator per run (design) |
| Measurement modes | Throughput and Latency |
| Timer | `std::chrono::steady_clock` |
| Percentile convention | Nearest rank |
| Throughput summary | Median of five Throughput-mode runs |
| Latency summary | Median of each reported statistic across five Latency-mode runs |

The two logs contain 80 measured runs, 8,000,000 measured incoming order submissions and reported summaries representing 4,000,000 latency samples. Warm-up runs are not included in the logs. The same seed does not guarantee identical distribution output across different C++ standard library implementations.

| Operation | Simulation timer | Per-order latency timer |
| --- | --- | --- |
| Engine and generator construction | Excluded | Excluded |
| Initial book preparation | Excluded | Excluded |
| Order generation | Included | Excluded |
| Engine validation, matching and book updates | Included | Included |
| Trade creation and history updates | Included | Included |
| Aggregate counters and volume | Included | Excluded |
| Per-order timing and sample collection (Latency mode) | Included | Sampling surrounds the engine call |
| Initial sample vector reservation | Excluded | Excluded |
| Percentile calculation and terminal output | Excluded | Excluded |
| Networking, exchange gateway and risk checks | Not included | Not included |

Order throughput = processed incoming orders / elapsed seconds. Trade throughput = executions / elapsed seconds. Per-order latency excludes order generation and aggregate counters but includes timing-boundary overhead. Nearest-rank percentile uses sorted index `ceil(p * n) - 1` for fractional percentile `p` and nonempty sample count `n`.

## 5. Correctness checks

| Workload | Orders | Accepted | Rejected | Trades | Traded volume |
| --- | ---: | ---: | ---: | ---: | ---: |
| InsertionHeavy | 100,000 | 100,000 | 0 | 0 | 0 |
| MultiLevel | 100,000 | 100,000 | 0 | 0 | 0 |
| Mixed | 100,000 | 100,000 | 0 | 84,028 | 2,149,794 |
| MatchingHeavy | 100,000 | 100,000 | 0 | 400,000 | 400,000 |

All 80 logged repetitions have the expected aggregate counts. The reported sample count is 100,000 in each latency-mode run; all reported latency summaries satisfy `min <= P50 <= P95 <= P99 <= P99.9 <= max`. These checks do not replace unit or integration tests, nor independently verify the trade sequence or raw percentile computation.

## 6. Throughput comparison

Median of five Throughput-mode repetitions per workload and build. Speedup = Release / Debug; improvement = (Release / Debug - 1) × 100%.

| Workload | Debug orders/s | Release orders/s | Speedup | Improvement |
| --- | ---: | ---: | ---: | ---: |
| InsertionHeavy | 672,207 | 4,396,400 | 6.54x | 554.0% |
| MultiLevel | 575,003 | 2,071,180 | 3.60x | 260.2% |
| Mixed | 571,015 | 3,390,840 | 5.94x | 493.8% |
| MatchingHeavy | 231,667 | 1,202,170 | 5.19x | 418.9% |

### Duration and trade throughput

| Workload | Debug ms | Release ms | Debug trades/s | Release trades/s |
| --- | ---: | ---: | ---: | ---: |
| InsertionHeavy | 148.764 | 22.746 | 0 | 0 |
| MultiLevel | 173.912 | 48.282 | 0 | 0 |
| Mixed | 175.127 | 29.491 | 479,813 | 2,849,260 |
| MatchingHeavy | 431.654 | 83.183 | 926,668 | 4,808,660 |

The original reporter labels trade throughput as `orders/sec`; values above are interpreted as trades/s, consistent with the logged trade counts and durations.

### Run-to-run variability

Observed minimum and maximum throughput across five repetitions (orders/s).

| Workload | Debug min | Debug max | Release min | Release max |
| --- | ---: | ---: | ---: | ---: |
| InsertionHeavy | 456,734 | 691,824 | 3,050,310 | 4,793,770 |
| MultiLevel | 544,898 | 614,049 | 1,718,170 | 2,186,300 |
| Mixed | 513,122 | 587,733 | 2,732,960 | 3,808,060 |
| MatchingHeavy | 228,817 | 234,907 | 1,156,640 | 1,261,650 |

## 7. Order-processing latency

All values are in **nanoseconds**. Each cell is the median of the five per-run reported values, including mean, minimum and maximum; the maximum column is not the worst observation across all runs. Percentiles are not pooled across repetitions.

### Debug

| Workload | Min | Mean | P50 | P95 | P99 | P99.9 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| InsertionHeavy | 600 | 1,061.63 | 900 | 1,100 | 1,400 | 41,300 | 4,249,400 |
| MultiLevel | 700 | 1,340.65 | 1,100 | 1,800 | 2,400 | 29,400 | 3,396,700 |
| Mixed | 500 | 1,426.95 | 1,100 | 3,100 | 4,300 | 8,100 | 451,700 |
| MatchingHeavy | 3,900 | 5,138.95 | 4,600 | 6,600 | 8,500 | 47,500 | 2,098,000 |

### Release

| Workload | Min | Mean | P50 | P95 | P99 | P99.9 | Max |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| InsertionHeavy | 100 | 236.12 | 100 | 200 | 300 | 36,600 | 2,109,700 |
| MultiLevel | 100 | 435.44 | 300 | 500 | 700 | 32,900 | 1,416,500 |
| Mixed | 0 | 258.87 | 200 | 500 | 800 | 3,800 | 464,800 |
| MatchingHeavy | 300 | 1,043.10 | 800 | 1,700 | 2,800 | 13,000 | 2,050,900 |

### Reduction from Debug to Release

Reduction = (Debug - Release) / Debug × 100%; negative values indicate regression.

| Workload | P50 reduction | P95 reduction | P99 reduction | P99.9 reduction |
| --- | ---: | ---: | ---: | ---: |
| InsertionHeavy | 88.9% | 81.8% | 78.6% | 11.4% |
| MultiLevel | 72.7% | 72.2% | 70.8% | -11.9% |
| Mixed | 81.8% | 83.9% | 81.4% | 53.1% |
| MatchingHeavy | 82.6% | 74.2% | 67.1% | 72.6% |

## 8. Latency instrumentation comparison

Release median order throughput (orders/s) in each measurement mode.

| Workload | Throughput mode | Latency mode | Observed reduction |
| --- | ---: | ---: | ---: |
| InsertionHeavy | 4,396,400 | 3,304,040 | 24.8% |
| MultiLevel | 2,071,180 | 1,973,270 | 4.7% |
| Mixed | 3,390,840 | 2,963,810 | 12.6% |
| MatchingHeavy | 1,202,170 | 876,347 | 27.1% |

The observed differences include clock readings, sample insertion and run-to-run variation. They are not isolated measurements of timer overhead.

## 9. Interpretation and optimization hypotheses

| Observation | Candidate explanation (not confirmed) | Proposed experiment |
| --- | --- | --- |
| InsertionHeavy P99.9 = 36.6 us; P50 = 100 ns | Hash rehashes, allocations, page faults, scheduling | Trace allocations and rehash events; compare explicit reservation and pools independently |
| MultiLevel throughput ~53% below InsertionHeavy in Release | Tree traversal, price-level allocation and poor cache locality | Profile lookups and compare price-level representations |
| MultiLevel P99.9 worsens from 29.4 to 32.9 us | Rare slow paths or environmental variability | Repeat under controlled conditions; correlate outliers with events |
| MatchingHeavy generates four trades per order | Trade vector/history growth and order/index deletion | Measure allocation counts and reserve or reuse storage experimentally |

These observations guide Phase 5 and later profiling; the logs alone do not establish causality. Do not attribute improvements to one optimization unless the experiment isolates it.

## 10. Reproduction

From the repository root, with the benchmark source and configuration restored, use PowerShell. The benchmark executable is linked to `trading_core`; it is not an execution-time assertion in CTest.

```powershell
cmake -S . -B build/debug -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug --target simulation_benchmark
cmake -S . -B build/release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --target simulation_benchmark
```

Keep each experiment in a separate directory; for example, a new rerun (not the preserved original baseline):

```powershell
New-Item -ItemType Directory -Path benchmarks/benchmark_results/rerun_v1
.\build\debug\simulation_benchmark.exe |
    Tee-Object -FilePath benchmarks/benchmark_results/rerun_v1/debug.txt
.\build\release\simulation_benchmark.exe |
    Tee-Object -FilePath benchmarks/benchmark_results/rerun_v1/release.txt
```

Use a fresh directory name for each rerun. Check exit status after each executable and confirm the successful-completion message and expected counters. Record exact Git revision and clean/dirty state, effective compiler flags, workload configuration and environment. Keep power policy and background load consistent, and repeat measurements where necessary. Compare like-for-like measurement modes and workload sizes.

## 11. Limitations

- Synthetic order flow is not recorded exchange traffic; no network, serialization or exchange round-trip latency is measured.
- Observed latency values are quantized in 100 ns increments, including zero-ns Mixed minima; these are not evidence of instantaneous execution or 1 ns clock accuracy.
- Clock instrumentation affects the measured workload. CPU affinity, frequency, OS scheduling and page faults are not controlled or independently measured.
- Five repetitions provide an initial baseline, not confidence intervals or a comprehensive characterization of rare tails.
- Raw per-order samples were not exported, so reported percentiles cannot be independently recalculated. No profiler trace establishes the causes of spikes.
- Logs and metadata lack an independently verifiable exact benchmark source revision.

## 12. Baseline artifacts and future comparisons

Store the original logs and generated summaries under `benchmarks/benchmark_results/baseline_v1/`:

- [Debug log](../benchmarks/benchmark_results/baseline_v1/debug.txt)
- [Release log](../benchmarks/benchmark_results/baseline_v1/release.txt)
- [Environment](../benchmarks/benchmark_results/baseline_v1/environment.txt)
- [Results summary](../benchmarks/benchmark_results/baseline_v1/results.txt)

Add a README link to `docs/benchmarks.md`. Preserve V1, even if subsequent runs produce different numbers.

| Version | Change | Mixed orders/s | Mixed P99 (ns) | Mixed P99.9 (ns) |
| --- | --- | ---: | ---: | ---: |
| V1 | Original STL implementation | 3,390,840 | 800 | 3,800 |
| Future | Hash capacity reservation | — | — | — |
| Future | Object pooling | — | — | — |
| Future | Trade storage optimization | — | — | — |
| Future | Price-level representation | — | — | — |

Future rows are proposed experiments, not implemented optimizations or promised performance gains.

## 13. Phase 4 market replay measurement

The CSV replay pipeline added after the original V1 run reports loading/validation duration separately from event-processing duration. Replay throughput uses all ADD and CANCEL events as its denominator. ADD, CANCEL and trade rates share the total replay execution duration; they are not isolated operation benchmarks. The combined duration is the sum of the two measured stages, excluding intervening terminal reporting.

The original V1 results above are synthetic simulation measurements only. No numeric replay performance baseline is claimed here, and the final Phase 4 revision should be benchmarked again before evaluating memory optimizations. Keep the original V1 logs and metadata unchanged and save the new measurements in a separate directory.
