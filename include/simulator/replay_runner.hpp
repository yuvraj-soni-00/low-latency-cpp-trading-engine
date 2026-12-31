#pragma once

#include <cstddef>
#include <vector>
#include <chrono>
#include <optional>

#include "market_event.hpp"
#include "matching_engine.hpp"

namespace trading::simulator {

    struct ReplayResult {
        std::size_t total_events{};
        std::size_t total_adds{};
        std::size_t total_cancels{};

        std::size_t accepted_orders{};
        std::size_t rejected_orders{};

        std::size_t successful_cancels{};
        std::size_t failed_cancels{};

        std::size_t total_trades{};

        std::optional<Quantity> total_traded_volume{0};
        std::chrono::nanoseconds elapsed{};
    };

    class ReplayRunner {

        Engine& engine_;

    public:

        explicit ReplayRunner(Engine& engine);

        ReplayResult run(
            const std::vector<MarketEvent>& events
        );
    };

}