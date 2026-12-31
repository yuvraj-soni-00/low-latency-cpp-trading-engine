#include "replay_runner.hpp"

#include <variant>
#include <type_traits>
#include <limits>

namespace trading::simulator {

    using Clock = std::chrono::steady_clock;

    ReplayRunner::ReplayRunner(Engine& engine)
        : engine_(engine) {}

    ReplayResult ReplayRunner::run(
        const std::vector<MarketEvent>& events
    ) {
        ReplayResult result{};

        constexpr Quantity MAX =
            std::numeric_limits<Quantity>::max();

        result.total_events = events.size();

        const auto start = Clock::now();

        for (const auto& event : events) {

            std::visit(
                [&](const auto& payload) {

                    using T =std::decay_t<decltype(payload)>;

                    // ADD event
                    if constexpr (std::is_same_v<T, AddEvent>) {

                        ++result.total_adds;

                        auto order_result =
                            engine_.process_order(payload.order);

                        if (order_result.accepted) {

                            ++result.accepted_orders;

                            result.total_trades +=
                                order_result.trades.size();

                            // Accumulate traded volume safely
                            if (result.total_traded_volume) {

                                for (const auto& execution :
                                     order_result.trades) {

                                    if (execution.quantity >
                                        MAX - *result.total_traded_volume) {

                                        result.total_traded_volume =
                                            std::nullopt;

                                        break;
                                    }

                                    *result.total_traded_volume +=
                                        execution.quantity;
                                }
                            }
                        }
                        else {
                            ++result.rejected_orders;
                        }
                    }

                    // CANCEL event
                    else if constexpr (
                        std::is_same_v<T, CancelEvent>
                    ) {

                        ++result.total_cancels;

                        if (engine_.cancel_order(payload.orderid)) {
                            ++result.successful_cancels;
                        }
                        else {
                            ++result.failed_cancels;
                        }
                    }

                },
                event.payload
            );
        }

        const auto end = Clock::now();

        result.elapsed =
            std::chrono::duration_cast<std::chrono::nanoseconds>(
                end - start
            );

        return result;
    }

}