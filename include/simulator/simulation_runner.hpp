#pragma once
#include "order_flow_generator.hpp"
#include "matching_engine.hpp"
#include <cstddef>
namespace trading::simulator{
    struct SimulationResult{
        std::size_t total_trades{};
        std::size_t accepted_orders{};
        std::size_t rejected_orders{};
        std::size_t total_orders{};
    };

    class SimulationRunner{
        OrderFlowGenerator& generator_;
        Engine& engine_;

        public:
        SimulationRunner(OrderFlowGenerator& g, Engine& eng);
        SimulationResult run(std::size_t n);
    };

}