#pragma once 
#include <ostream>
#include "simulation_runner.hpp"
#include "replay_runner.hpp"

namespace trading::simulator{
    class TradeReporter{
        std::ostream& out_;

        public:
        explicit TradeReporter(std::ostream& o);
        void report_trade(const trade& trade) const;
        void report_order_result(const Orderprocessingresult& result) const;
        void report_simulation_result(const SimulationResult& result) const;
        void report_trade_range(const std::vector<trade>& history, std::size_t s, std::size_t e) const;
        void report_replay_result(const ReplayResult& result) const;

    };
}