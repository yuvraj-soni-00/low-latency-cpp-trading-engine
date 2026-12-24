#include <simulation_runner.hpp>
#include <order_flow_generator.hpp>
#include <limits>
#include <cstddef>
#include <iostream>
#include <string_view>
#include <array>
#include <trade_reporter.hpp>
#include <exception>

constexpr std::size_t TRADES_PER_ORDER = 4;

namespace trading{

    enum class BenchmarkWorkload{
        InsertionHeavy,
        MultiLevel,
        Mixed,
        MatchingHeavy
    };

    simulator::OrderFlowConfig make_config(BenchmarkWorkload work){
        simulator::OrderFlowConfig config;
        switch (work){
            case BenchmarkWorkload::InsertionHeavy:{
                config.reference_price = 100;
                config.min_offset = 0;
                config.max_offset = 0;
                config.min_quantity = 1;
                config.max_quantity = 100;
                config.buy_prob = 1.0;
                config.seed = 42;
                config.starting_Id = 1001;
                break;
            }
            case BenchmarkWorkload::MatchingHeavy:{
                config.reference_price = 100;
                config.min_offset = 0;
                config.max_offset = 0;
                config.min_quantity = 4;
                config.max_quantity = 4;
                config.buy_prob = 1.0;
                config.seed = 42;
                break;
            }
            case BenchmarkWorkload::Mixed:{
                config.reference_price = 100;
                config.min_offset = -2;
                config.max_offset = 2;
                config.min_quantity = 1;
                config.max_quantity = 100;
                config.buy_prob = 0.5;
                config.seed = 42;
                config.starting_Id = 1001;
                break;
            }
            case BenchmarkWorkload::MultiLevel:{
                config.reference_price = 100000;
                config.min_offset = -10000;
                config.max_offset = 10000;
                config.min_quantity = 1;
                config.max_quantity = 100;
                config.buy_prob = 1.0;
                config.seed = 42;
                config.starting_Id = 1001;
                break;
            }
            default:
                throw std::invalid_argument("Invalid benchmark workload");
        }
        return config; 
    }

    void prepare_book(Engine& engine, BenchmarkWorkload workload, std::size_t n){
        if (workload != BenchmarkWorkload::MatchingHeavy) return;

        constexpr std::size_t MAX_COUNT =
            std::numeric_limits<std::size_t>::max();

        constexpr OrderId MAX_ID =
            std::numeric_limits<OrderId>::max();

        // Prevent multiplication overflow
        if (n > MAX_COUNT / TRADES_PER_ORDER) {
            throw std::overflow_error("Resting order count overflow");
        }

        // Ensure sufficient IDs for resting and incoming orders
        if (n > (MAX_ID - 1) / (TRADES_PER_ORDER -1)) {
            throw std::overflow_error("Insufficient order IDs");
        }
        
        auto resting_order = n*TRADES_PER_ORDER;

        for (std::size_t i = 0; i<resting_order; i++){
            Order order{};
            order.orderid = static_cast<OrderId> (i)+1;
            order.price = 100;
            order.quantity = 1;
            order.side = Side::Sell;

            Orderprocessingresult result = engine.process_order(order);
            
            if (!result.accepted || !result.trades.empty() || result.remaining_quantity!=1){
                throw std::runtime_error("Failed to prepare benchmark order book");
            }
        }

    }

    simulator::SimulationResult run_benchmark(BenchmarkWorkload workload, std::size_t order_count, simulator::MeasurementMode mode){
        Engine engine;
        simulator::OrderFlowConfig config = make_config(workload);
        prepare_book(engine, workload, order_count);

        if (workload == BenchmarkWorkload::MatchingHeavy) config.starting_Id = order_count*TRADES_PER_ORDER+1;

        simulator::OrderFlowGenerator generator(config);

        simulator::SimulationRunner simulate(generator, engine);

        simulator::SimulationResult result = simulate.run(order_count, mode);

        return result;
    }

    std::string_view workload_name(BenchmarkWorkload name){
        switch (name){
            case BenchmarkWorkload::InsertionHeavy:
                return "InsertionHeavy";
            case BenchmarkWorkload::MultiLevel:
                return "MultiLevel";
            case BenchmarkWorkload::Mixed:
                return "Mixed";
            case BenchmarkWorkload::MatchingHeavy:
                return "MatchingHeavy";
        }
        return "Unknown";
    }

    std::string_view measurement_mode_name(simulator::MeasurementMode mode){
        switch (mode){
            case simulator::MeasurementMode::Latency:{
                return "Latency";
            }
            case simulator::MeasurementMode::Throughput:{
                return "Throughput";

            }
        }
        return "Unknown";
    }

}

namespace measurement = trading::simulator;

int main(){
    try{
        constexpr std::size_t ORDER_COUNT = 100000;
        constexpr std::size_t WARMUP_RUNS = 1;
        constexpr std::size_t MEASURED_RUNS = 5;
        std::array<trading::BenchmarkWorkload, 4> workload{trading::BenchmarkWorkload::InsertionHeavy,
        trading::BenchmarkWorkload::MatchingHeavy, trading::BenchmarkWorkload::Mixed, trading::BenchmarkWorkload::MultiLevel};

        std::array<measurement::MeasurementMode, 2> measurement_mode{measurement::MeasurementMode::Latency,
        measurement::MeasurementMode::Throughput};

        trading::simulator::TradeReporter reporter(std::cout);

        for (const auto& w : workload){
            for (const auto& m : measurement_mode){

                std::cout << "\n========================================\n"
                          << "Workload: " << trading::workload_name(w) << '\n'
                          << "Measurement mode: "
                          << trading::measurement_mode_name(m) << '\n'
                          << "Orders: " << ORDER_COUNT << '\n'
                          << "========================================\n";

                for (std::size_t i=0; i<WARMUP_RUNS; i++){
                    run_benchmark(w, ORDER_COUNT, m);
                }

                for (std::size_t j=0; j<MEASURED_RUNS; j++){

                    auto result = run_benchmark(w, ORDER_COUNT, m);
                    if (result.total_orders != ORDER_COUNT ||
                        result.accepted_orders != ORDER_COUNT ||
                        result.rejected_orders != 0) {

                        throw std::runtime_error(
                            "Invalid benchmark order statistics"
                        );
                    }

                    // Insertion workload validation
                    if (w == trading::BenchmarkWorkload::InsertionHeavy ||
                        w == trading::BenchmarkWorkload::MultiLevel) {

                        if (result.total_trades != 0 ||
                            !result.total_traded_volume ||
                            *result.total_traded_volume != 0) {

                            throw std::runtime_error(
                                "Unexpected trades in insertion workload"
                            );
                        }
                    }
                    // Matching-heavy workload validation
                    if (w == trading::BenchmarkWorkload::MatchingHeavy) {

                        const auto expected_trades = ORDER_COUNT * TRADES_PER_ORDER;

                        if (result.total_trades != expected_trades ||
                            !result.total_traded_volume ||
                            *result.total_traded_volume != expected_trades) {

                            throw std::runtime_error(
                                "Invalid matching-heavy statistics"
                            );
                        }
                    }
                    // Validate latency sample count
                    const std::size_t expected_samples = m == trading::simulator::MeasurementMode::Latency? ORDER_COUNT : 0;

                    if (result.latency_samples.size() != expected_samples) {
                        throw std::runtime_error(
                            "Invalid latency sample count"
                        );
                    }

                    std::cout << "\nRepetition: "<< j + 1 << '/' << MEASURED_RUNS << '\n';

                    reporter.report_simulation_result(result);

                    // Calculate and report latency statistics
                    if (m == trading::simulator::MeasurementMode::Latency) {

                        auto stats = trading::simulator::SimulationRunner::calculate_latency_stats(result.latency_samples);

                        if (!stats) {
                            throw std::runtime_error(
                                "Latency statistics unavailable"
                            );
                        }

                        std::cout
                            << "\nLatency statistics:\n"
                            << "Samples: " << stats->sample_count << '\n'
                            << "Minimum: " << stats->minimum.count() << " ns\n"
                            << "Mean: " << stats->mean_ns << " ns\n"
                            << "P50: " << stats->p50.count() << " ns\n"
                            << "P95: " << stats->p95.count() << " ns\n"
                            << "P99: " << stats->p99.count() << " ns\n"
                            << "P99.9: " << stats->p999.count() << " ns\n"
                            << "Maximum: " << stats->maximum.count() << " ns\n";
                    }

                }
            }
        }

        std::cout << "\nAll benchmarks completed successfully.\n";

        return 0;
    }
    catch (std::exception e){
        std::cout<<"Benchmark failed: " <<e.what()<<"\n"<<std::endl;
        return 1;
    }
}