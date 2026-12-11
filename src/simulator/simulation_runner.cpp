#include "simulation_runner.hpp"

namespace trading::simulator{

    SimulationRunner::SimulationRunner(OrderFlowGenerator& g, Engine& eng): generator_(g), engine_(eng){};

    SimulationResult SimulationRunner::run(std::size_t n){
        SimulationResult result{};

        for (std::size_t i = 0; i<n; i++){
            Order order = generator_.generate_order();
            auto o_result = engine_.process_order(order);
            result.total_orders++;
            if (o_result.accepted){
                result.accepted_orders++;
                result.total_trades += o_result.trades.size();
            }
            else result.rejected_orders++;
        }

        return result;
    }
}