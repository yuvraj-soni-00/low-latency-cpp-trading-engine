#pragma once
#include "order_flow_generator.hpp"
#include "matching_engine.hpp"
#include <cstddef>
#include <chrono>
#include <numeric>
#include <algorithm>
using Clock = std::chrono::steady_clock;
namespace trading::simulator{
    enum class MeasurementMode{
        Throughput,
        Latency
    };

    struct LatencyStatistics{
        std::size_t sample_count{0};
        std::chrono::nanoseconds maximum;
        std::chrono::nanoseconds minimum;
        double mean_ns{0};
        std::chrono::nanoseconds p50;
        std::chrono::nanoseconds p95;
        std::chrono::nanoseconds p99;
        std::chrono::nanoseconds p999;

    };

    struct SimulationResult{
        std::size_t total_trades{};
        std::size_t accepted_orders{};
        std::size_t rejected_orders{};
        std::size_t total_orders{};
        std::optional<Quantity> total_traded_volume{0};
        std::chrono::nanoseconds elapsed{0};
        std::vector<std::chrono::nanoseconds> latency_samples;
    };

    class SimulationRunner{
        OrderFlowGenerator& generator_;
        Engine& engine_;

        public:
        SimulationRunner(OrderFlowGenerator& g, Engine& eng);
        SimulationResult run(std::size_t n, MeasurementMode mode = MeasurementMode::Throughput);
        static std::optional<LatencyStatistics> calculate_latency_stats(const std::vector<std::chrono::nanoseconds>& sample);

    };

}