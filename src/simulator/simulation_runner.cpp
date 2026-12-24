#include "simulation_runner.hpp"

namespace trading::simulator{

    SimulationRunner::SimulationRunner(OrderFlowGenerator& g, Engine& eng): generator_(g), engine_(eng){};

    SimulationResult SimulationRunner::run(std::size_t n, MeasurementMode mode){
        SimulationResult result{};
        constexpr Quantity MAX = std::numeric_limits<Quantity>::max();
        if (mode == MeasurementMode::Latency) result.latency_samples.reserve(n);
        auto start = Clock::now();
        result.total_orders = n;
        for (std::size_t i = 0; i<n; i++){
            Order order = generator_.generate_order();

            Clock::time_point start_l{};

            if (mode == MeasurementMode::Latency) {
                start_l = Clock::now();
            }

            auto o_result = engine_.process_order(order);

            if (mode == MeasurementMode::Latency){
                auto end_l = Clock::now();
                result.latency_samples.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(end_l - start_l));
            }

            if (o_result.accepted){
                result.accepted_orders++;
                result.total_trades += o_result.trades.size();
                if (result.total_traded_volume){
                    for (const auto& i: o_result.trades){
                        if (i.quantity > MAX - *result.total_traded_volume) {
                            result.total_traded_volume = std::nullopt;
                            break;
                        }
                        *result.total_traded_volume+=i.quantity;
                    }
                }
            }
            else result.rejected_orders++;
        }
        auto end = Clock::now();

        result.elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(end - start);

        return result;
    }

    std::optional<LatencyStatistics> SimulationRunner::calculate_latency_stats(const std::vector<std::chrono::nanoseconds>& sample){
        std::size_t n = sample.size();
        if (n==0) return std::nullopt;
        LatencyStatistics stats;
        stats.sample_count = n;

        long double acc{0};
        for (const auto& i : sample) acc += i.count();
        stats.mean_ns = acc/n;

        std::vector<std::chrono::nanoseconds> copy_sample = sample;
        std::sort(copy_sample.begin(), copy_sample.end());

        stats.minimum = copy_sample[0];
        stats.maximum = copy_sample[n - 1];

        stats.p50 = copy_sample[n-n/2-1];
        stats.p95 = copy_sample[n-n/20-1];
        stats.p99 = copy_sample[n-n/100-1];
        stats.p999 = copy_sample[n-n/1000-1];

        return stats;
    }

}